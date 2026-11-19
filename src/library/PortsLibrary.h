#pragma once
#include "config/GamelistParser.h"
#include "launch/PosixProcess.h"
#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace ports {
inline std::string lower(std::string value){for(auto& c:value)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));return value;}
inline bool isManager(const std::filesystem::path& path){return lower(path.filename().string())=="portmaster.sh";}
inline std::filesystem::path scriptPath(const std::filesystem::path& root,const std::filesystem::path& path){
    const auto base=std::filesystem::weakly_canonical(root),script=std::filesystem::canonical(path);
    if(script.parent_path()!=base || lower(script.extension().string())!=".sh" || !std::filesystem::is_regular_file(script))
        throw std::runtime_error("Port script must be a regular .sh file in the ports folder.");
    return script;
}
inline bool regular(const std::filesystem::path& path){std::error_code error;return std::filesystem::is_regular_file(path,error);}
inline std::string folderKey(std::string value){
    value=lower(value);value.erase(std::remove_if(value.begin(),value.end(),[](unsigned char c){return !std::isalnum(c);}),value.end());return value;
}
struct LocalFolder {std::filesystem::path path;std::vector<Game> metadata;};
inline std::vector<LocalFolder> localFolders(const std::filesystem::path& root){
    std::vector<LocalFolder> result;
    for(const auto& entry:std::filesystem::directory_iterator(root)){
        if(entry.is_symlink() || !entry.is_directory() || lower(entry.path().filename().string())=="portmaster")continue;
        LocalFolder folder{entry.path(),{}};
        for(const auto* name:{"gameinfo.xml","metadata.xml","gamelist.xml"}){
            const auto path=entry.path()/name;std::error_code error;
            if(!regular(path) || std::filesystem::file_size(path,error)>1024*1024 || error)continue;
            for(auto& item:GamelistParser{}.parse(path))folder.metadata.push_back(std::move(item.second));
        }
        result.push_back(std::move(folder));
    }
    std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){return a.path<b.path;});return result;
}
inline std::filesystem::path localImage(const LocalFolder& folder){
    for(const auto& directory:{folder.path,folder.path/"assets",folder.path/"images"}){
        std::error_code error;std::vector<std::filesystem::path> images;
        for(std::filesystem::directory_iterator it(directory,error),end;!error && it!=end;it.increment(error))
            if(regular(it->path()))images.push_back(it->path());
        for(const auto* stem:{"cover","boxart","screenshot","logo","icon"})
            for(const auto* extension:{".png",".jpg",".jpeg",".webp",".bmp"})
                for(const auto& image:images)if(lower(image.filename().string())==std::string(stem)+extension)return image;
    }
    return {};
}
inline void addLocalMetadata(Game& game,const std::filesystem::path& root,const std::filesystem::path& script,const std::vector<LocalFolder>& folders){
    const bool keepImage=game.artworkOrigin!=ArtworkOrigin::Generated && !game.image.empty() && regular(game.image);
    std::filesystem::path image;std::vector<const LocalFolder*> associated;
    for(const auto& folder:folders){
        const auto key=folderKey(script.stem().string());
        bool belongs=lower(folder.path.filename().string())==lower(script.stem().string()) || (!key.empty() && folderKey(folder.path.filename().string())==key);
        for(const auto& metadata:folder.metadata){
            const std::filesystem::path path=metadata.path;
            if(path.filename()!=script.filename() || (path.parent_path()!=folder.path && path.parent_path()!=root))continue;
            belongs=true;
            for(auto member:{&Game::name,&Game::description,&Game::developer,&Game::publisher,&Game::genre,&Game::players,&Game::releaseDate})
                if((game.*member).empty())game.*member=metadata.*member;
            if(!keepImage && image.empty() && !metadata.image.empty()){
                if(regular(metadata.image))image=metadata.image;
                else{
                    // PortMaster gameinfo paths are relative to ports/, even
                    // though gameinfo.xml lives inside the game's own folder.
                    const auto alternate=(root/std::filesystem::path(metadata.image).lexically_relative(folder.path)).lexically_normal();
                    if(regular(alternate))image=alternate;
                }
            }
        }
        if(belongs)associated.push_back(&folder);
    }
    if(keepImage)return;
    if(image.empty())for(const auto* folder:associated){image=localImage(*folder);if(!image.empty())break;}
    if(!image.empty()){game.image=image.string();game.artworkOrigin=ArtworkOrigin::Original;}
}
inline std::vector<Game> scan(const std::filesystem::path& root){
    std::vector<Game> games;if(!std::filesystem::exists(root))return games;
    const auto metadata=GamelistParser{}.parse(root/"gamelist.xml");
    const auto folders=localFolders(root);
    for(const auto& entry:std::filesystem::directory_iterator(root)){
        if(entry.path().filename().string().front()=='.' || lower(entry.path().extension().string())!=".sh" || isManager(entry.path()) || !entry.is_regular_file())continue;
        std::filesystem::path path;try{path=scriptPath(root,entry.path());}catch(const std::exception&){continue;}
        Game game;const auto found=metadata.find(std::filesystem::absolute(entry.path()).lexically_normal().string());if(found!=metadata.end())game=found->second;
        addLocalMetadata(game,root,entry.path(),folders);
        game.path=path.string();if(game.name.empty())game.name=entry.path().stem().string();
        game.systemId="ports";game.systemTitle="Ports";game.logicalRoot=root.string();game.relativePath=entry.path().filename().string();games.push_back(std::move(game));
    }
    std::sort(games.begin(),games.end(),[](const auto& a,const auto& b){return lower(a.name)<lower(b.name);});return games;
}
inline LaunchRequest prepare(const std::filesystem::path& root,const std::filesystem::path& path){
    const auto script=scriptPath(root,path);LaunchRequest request;
    request.arguments={"/bin/bash",script.string()};request.workingDirectory=root;return request;
}
}
