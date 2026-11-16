#include "StateCatalog.h"
#include "launch/StateIdentity.h"
#include <algorithm>
#include <set>
#include <stdexcept>
#include <fcntl.h>
#include <unistd.h>

namespace fs=std::filesystem;
namespace {
std::string suffix(const std::string& name){
    if(name.find("flycast2022")!=std::string::npos)return ".fc2022-rrstate.auto";
    if(name.find("flycast2021le")!=std::string::npos)return ".fc2021le-rrstate.auto";
    if(name.find("flycast2021")!=std::string::npos)return ".fc2021-rrstate.auto";
    return ".rrstate.auto";
}
bool regular(const fs::path& file,std::uintmax_t maximum,struct stat& info){
    return !lstat(file.c_str(),&info) && S_ISREG(info.st_mode) && info.st_size>0 && static_cast<std::uintmax_t>(info.st_size)<=maximum;
}
void copyExclusive(const fs::path& source,const fs::path& destination,std::uintmax_t limit){
    struct stat info{};if(!regular(source,limit,info))throw std::runtime_error("Invalid saved-state file");
    const int in=open(source.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);
    if(in<0)throw std::runtime_error("Cannot read saved state");
    std::string temporary=destination.string()+".XXXXXX";const int out=mkstemp(temporary.data());
    if(out<0){close(in);throw std::runtime_error("Cannot stage saved state");}
    try{
        std::uintmax_t total=0;char buffer[32768];
        while(true){const auto n=read(in,buffer,sizeof(buffer));if(n<0 && errno==EINTR)continue;if(n<0)throw std::runtime_error("Cannot read saved state");if(!n)break;
            total+=n;if(total>limit)throw std::runtime_error("Saved state exceeds size limit");
            for(ssize_t used=0;used<n;){const auto count=write(out,buffer+used,n-used);if(count<0 && errno==EINTR)continue;if(count<=0)throw std::runtime_error("Cannot write saved state");used+=count;}}
        if(total!=static_cast<std::uintmax_t>(info.st_size) || fsync(out))throw std::runtime_error("Saved state changed while copying");
        // link() provides no-replace publication on ext4; exFAT lacks hard links,
        // so reserve the destination first, then rename under the caller's lock.
        const int reserved=open(destination.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);
        if(reserved<0)throw std::runtime_error("Saved-state destination already exists");
        close(reserved);
        if(rename(temporary.c_str(),destination.c_str())){unlink(destination.c_str());throw std::runtime_error("Cannot publish saved state");}
    }catch(...){close(in);close(out);unlink(temporary.c_str());throw;}
    close(in);close(out);
}
}
fs::path coreSaveDirectory(const fs::path& root,const StateCore& core,const std::string& legacyCore,bool isolate){
    if(!isolate || (core.name==legacyCore && core.source=="system"))return root;
    return root/"cores"/(core.source=="user"?"user":"system")/core.name;
}
std::vector<SavedState> listSavedStates(const fs::path& root,const std::string& rom,
    const std::vector<StateCore>& cores,const std::string& legacyCore,bool isolate){
    if(cores.size()>32)throw std::runtime_error("Too many compatible cores");
    // Core binaries can exceed 80 MiB and live in compressed SquashFS. Do not
    // read them just to discover that no save exists. Audited catalog identities
    // remain fast; legacy/user cores are hashed only after a state is found.
    auto verified=cores;
    const auto identify=[](StateCore& core){
        if(core.identity.empty())core.identity=rr::state_identity::hashFile(core.path);
        return !core.identity.empty();
    };
    std::vector<SavedState> result;std::set<fs::path> seen;const auto romIdentity=rr::state_identity::romKey(rom);
    for(auto& candidate:verified){
        for(const auto& directory:{coreSaveDirectory(root,candidate,legacyCore,isolate),root})for(int slot=1;slot<=4;++slot){
            const auto file=directory/(fs::path(rom).stem().string()+suffix(candidate.name)+(slot==4?".latest":slot>1?std::to_string(slot-1):""));
            struct stat info{};if(!seen.insert(file).second || !regular(file,512*1024*1024,info))continue;
            const auto record=rr::state_identity::read(file);const auto savedHash=rr::state_identity::get(record,"core");
            const StateCore* owner=nullptr;
            // Prefer the directory's core when byte-identical cores share a hash.
            if(!savedHash.empty()){
                if(identify(candidate) && candidate.identity==savedHash)owner=&candidate;
                else for(auto& core:verified)if(identify(core) && core.identity==savedHash){owner=&core;break;}
            }else if(directory!=root && identify(candidate))owner=&candidate;
            else for(auto& core:verified)if(core.name==legacyCore && core.source=="system" && identify(core)){owner=&core;break;}
            SavedState state;state.slot=slot;state.path=file;state.timestamp=info.st_mtime>0?info.st_mtime:0;
            const auto pathText=file.string();state.id=rr::state_identity::hashBytes(pathText.data(),pathText.size());
            state.coreIdentity=savedHash;state.coreName=owner?owner->name:rr::state_identity::get(record,"coreFile");
            if(!owner && directory!=root)state.coreName=candidate.name;
            state.coreLabel=owner?owner->label:directory!=root?candidate.label+" (unavailable or changed)":state.coreName.empty()?"Unavailable core":state.coreName;
            if(owner && savedHash.empty())state.coreLabel="Unverified core";
            if(owner)state.corePath=owner->path;
            state.compatibility=(!owner && (!savedHash.empty() || directory!=root))?"incompatible":
                rr::state_identity::compatibility(record,owner?owner->identity:"",romIdentity);
            const auto bytes=rr::state_identity::get(record,"bytes");
            if(!bytes.empty() && bytes!=std::to_string(info.st_size))state.compatibility="incompatible";
            const auto preview=fs::path(file.string()+".png");struct stat image{};
            if(regular(preview,16*1024*1024,image))state.preview=preview;
            result.push_back(std::move(state));
        }
    }
    return result;
}
void stageSavedState(const SavedState& state,const fs::path& directory){
    if(state.path.parent_path()==directory)return;
    fs::create_directories(directory);const auto destination=directory/state.path.filename();
    if(fs::exists(fs::symlink_status(destination))){
        struct stat info{};
        if(!regular(destination,512*1024*1024,info) || rr::state_identity::hashFile(destination)!=rr::state_identity::hashFile(state.path))
            throw std::runtime_error("This core already has a different state in that slot; the existing state was preserved");
    }else copyExclusive(state.path,destination,512*1024*1024);
    for(const auto* ending:{".identity",".png"}){
        const auto from=fs::path(state.path.string()+ending),to=fs::path(destination.string()+ending);struct stat info{};
        if(!fs::exists(fs::symlink_status(to)) && regular(from,16*1024*1024,info))copyExclusive(from,to,16*1024*1024);
    }
}
