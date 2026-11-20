#include "GameStorages.h"
#include "model/DeviceCapabilities.h"
#include "library/RomScanner.h"
#include <pugixml.hpp>
#include <algorithm>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
namespace fs=std::filesystem;
namespace {
std::string replaceRoot(const std::string& value,const fs::path& from,const fs::path& to){
    const auto root=from.lexically_normal().string();
    const auto normalized=fs::path(value).is_absolute()?fs::path(value).lexically_normal().string():value;
    if(normalized==root)return to.string();
    if(normalized.compare(0,root.size()+1,root+'/')==0)return (to/fs::path(normalized).lexically_relative(from)).string();
    return value;
}
std::string gamePath(std::string path,const GameStorage& primary,const GameStorage& selected){
    path=replaceRoot(path,primary.root,selected.root);
    if(primary.root=="/storage/roms")path=replaceRoot(path,"/roms",selected.root);
    return path;
}
fs::path dataRoot(const GameStorage& card){return card.volumeRoot.empty()?card.root:card.volumeRoot;}
std::string savePath(std::string path,const GameStorage& primary,const GameStorage& selected){
    path=gamePath(std::move(path),primary,selected);
    if(primary.root=="/storage/roms"){
        path=replaceRoot(path,"/storage/saves",dataRoot(selected)/"saves");
        path=replaceRoot(path,"/storage/screenshots",dataRoot(selected)/"screenshots");
    }
    return path;
}
std::string biosPath(std::string path,const GameStorage& primary,const GameStorage& selected){
    path=replaceRoot(path,primary.root/"bios",dataRoot(selected)/"bios");
    path=gamePath(std::move(path),primary,selected);
    if(primary.root=="/storage/roms")path=replaceRoot(path,"/storage/bios",dataRoot(selected)/"bios");
    return path;
}
}
std::vector<GameStorage> GameStorages::discover(const fs::path& descriptor,const fs::path& mounts){
    std::error_code error;
    if(!fs::is_regular_file(descriptor,error)||fs::file_size(descriptor,error)>1024||error)return {};
    std::ifstream input(descriptor),table(mounts);std::vector<GameStorage> result;
    std::string line,id,path;
    while(result.size()<2&&std::getline(input,line)){
        std::istringstream row(line);std::string extra;
        if(!(row>>id>>path)||(row>>extra)||(id!="sd1"&&id!="sd2")||!fs::path(path).is_absolute()||fs::path(path).lexically_normal()!=fs::path(path))continue;
        if(std::any_of(result.begin(),result.end(),[&](const auto& r){return r.id==id||r.root==path;}))continue;
        table.clear();table.seekg(0);std::string device,where,type,options;bool mounted=false,readOnly=false;
        while(std::getline(table,line)){
            std::istringstream mount(line);if(!(mount>>device>>where>>type>>options))continue;
            const auto child=fs::path(where).lexically_relative(path).string();
            const bool secondary=id=="sd2"&&child.size()==32&&child.find_first_not_of("0123456789abcdefABCDEF")==std::string::npos;
            if((where==path||secondary)&&(type=="exfat"||type=="ext4"||type=="vfat"||type=="ntfs"||type=="fuseblk")){
                mounted=true;readOnly=(','+options+',').find(",ro,")!=std::string::npos;path=where;break;
            }
        }
        if(mounted){
            GameStorage card{id,id=="sd1"?"SD1":currentDeviceCapabilities().singleSdSlot()?"External storage":"SD2",path,path,readOnly,false};
            if(id=="sd2"){
                // Layout compatibility: Batocera-like volumes nest their ROMs;
                // AmberELEC/ArkOS normally keep system folders at volume root.
                std::error_code ec;const auto volume=fs::canonical(card.root,ec);
                if(!ec){const auto nested=fs::canonical(card.root/"roms",ec);
                    if(!ec&&fs::is_directory(nested,ec)){
                        const auto relative=nested.lexically_relative(volume);
                        if(!relative.empty()&&*relative.begin()!="..")card.root=card.volumeRoot/relative;
                    }
                }
                card.foreign=readOnly;
            }
            result.push_back(std::move(card));
        }
    }
    std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){return a.id<b.id;});return result;
}
System GameStorages::project(const System& base,const GameStorage& primary,const GameStorage& games,const GameStorage& bios){
    System result=base;result.path=gamePath(base.path,primary,games);
    if(games.id!=primary.id&&result.path!=base.path){
        // Reviewed aliases only; never execute or import another distro's config.
        std::vector<std::string> folders{fs::path(result.path).filename().string()};
        if(base.name=="megadrive")folders.push_back("genesis");
        if(base.name=="segacd")folders.push_back("megacd");
        if(base.name=="sega32x")folders.push_back("32x");
        if(base.name=="psx")folders.push_back("ps1");
        if(base.name=="neogeocd")folders.push_back("neocd");
        if(base.name=="atarijaguar")folders.push_back("jaguar");
        if(base.name=="virtualboy")folders.push_back("vb");
        if(base.name=="mame"){folders.push_back("mame2003-plus");folders.push_back("mame2003");}
        std::error_code ec;const auto cardRoot=fs::canonical(dataRoot(games),ec);
        const auto inside=[&](const fs::path& path){
            std::error_code error;const auto real=fs::canonical(path,error);if(error)return false;
            const auto relative=real.lexically_relative(cardRoot);return !relative.empty()&&*relative.begin()!="..";
        };
        if(fs::exists(result.path,ec)&&!inside(result.path))result.path.clear();
        for(const auto& folder:folders)if(fs::is_directory(games.root/folder,ec)&&inside(games.root/folder)){
            auto candidate=result;candidate.path=(games.root/folder).string();
            if(RomScanner::hasGames(candidate,{})){result.path=candidate.path;break;}
        }
    }
    if(result.retroRun){
        result.retroRun->workingDirectory=base.retroRun->workingDirectory==base.path?result.path:gamePath(result.retroRun->workingDirectory,primary,games);
        result.retroRun->saveDirectory=games.readOnly?
            (dataRoot(primary)/".retrorun/foreign"/dataRoot(games).filename()/"saves"/base.name).string():
            savePath(result.retroRun->saveDirectory,primary,games);
        result.retroRun->systemDirectory=biosPath(result.retroRun->systemDirectory,primary,bios);
    }
    return result;
}
std::vector<GameStorage> GameStorages::containingGames(const std::vector<GameStorage>& roots,const std::vector<System>& systems,const fs::path& config){
    std::vector<GameStorage> result;if(roots.empty())return result;
    for(const auto& root:roots)for(const auto& base:systems){
        const auto system=project(base,roots.front(),root,root);
        // Custom paths outside the card do not make every card appear populated.
        if(system.path.empty()||(root.id!=roots.front().id&&system.path==base.path))continue;
        if(RomScanner::hasGames(system,config)){result.push_back(root);break;}
    }
    return result;
}
void GameStorages::writeSystems(const fs::path& original,const fs::path& target,const GameStorage& primary,const GameStorage& games,const GameStorage& bios){
    pugi::xml_document document;if(!document.load_file(original.c_str()))throw std::runtime_error("Cannot read original systems configuration");
    for(auto node:document.child("systemList").children("system")){
        System base;base.name=node.child_value("name");base.path=node.child_value("path");base.retroRun=RetroRunConfig{};
        std::istringstream extensions(node.child_value("extension"));std::string extension;
        while(extensions>>extension)base.extensions.push_back(extension);
        auto launch=node.child("retrorun");
        base.retroRun->workingDirectory=launch.child_value("workingDirectory");
        base.retroRun->saveDirectory=launch.child_value("saveDirectory");
        base.retroRun->systemDirectory=launch.child_value("systemDirectory");
        const auto projected=project(base,primary,games,bios);
        node.child("path").text().set(projected.path.c_str());
        for(const char* key:{"workingDirectory","saveDirectory","systemDirectory"})if(auto field=launch.child(key)){
            field.text().set((std::string(key)=="systemDirectory"?projected.retroRun->systemDirectory:
                std::string(key)=="saveDirectory"?projected.retroRun->saveDirectory:projected.retroRun->workingDirectory).c_str());
        }
    }
    std::ostringstream output;document.save(output,"  ");const auto data=output.str();
    auto pattern=target.string()+".tmp-XXXXXX";
    std::vector<char> name(pattern.begin(),pattern.end());name.push_back(0);
    const int fd=mkstemp(name.data());const fs::path temporary=name.data();
    if(fd<0)throw std::runtime_error("Cannot prepare card systems configuration");
    if(fcntl(fd,F_SETFD,FD_CLOEXEC)<0){close(fd);unlink(temporary.c_str());throw std::runtime_error("Cannot protect card systems configuration");}
    std::size_t used=0;bool okay=true;
    while(used<data.size()){
        const auto count=write(fd,data.data()+used,data.size()-used);
        if(count<0&&errno==EINTR)continue;
        if(count<=0){okay=false;break;}used+=std::size_t(count);
    }
    if(close(fd)!=0)okay=false;
    if(okay&&rename(temporary.c_str(),target.c_str())==0)return;
    unlink(temporary.c_str());throw std::runtime_error("Cannot publish card systems configuration");
}
