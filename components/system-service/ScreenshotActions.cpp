#include "ScreenshotActions.h"
#include <filesystem>
#include <set>
#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <memory>
#include <dirent.h>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <cerrno>

namespace screenshot_actions {
namespace fs=std::filesystem;
namespace {
bool png(const std::string& name){
    if(name.empty() || name.front()=='.')return false;
    auto extension=fs::path(name).extension().string();
    std::transform(extension.begin(),extension.end(),extension.begin(),[](unsigned char c){return std::tolower(c);});return extension==".png";
}
bool erase(int directory,const std::string& name){
    struct stat image{};
    if(fstatat(directory,name.c_str(),&image,AT_SYMLINK_NOFOLLOW)!=0){if(errno==ENOENT)return false;throw std::runtime_error("Cannot inspect screenshot");}
    if(!S_ISREG(image.st_mode))return false;
    if(unlinkat(directory,name.c_str(),0)!=0)throw std::runtime_error("Cannot delete screenshot");
    const auto sidecar=name+".identity";struct stat identity{};
    if(fstatat(directory,sidecar.c_str(),&identity,AT_SYMLINK_NOFOLLOW)==0 && S_ISREG(identity.st_mode))
        if(unlinkat(directory,sidecar.c_str(),0)!=0)throw std::runtime_error("Cannot delete screenshot association");
    return true;
}
}
void remove(pugi::xml_node result,std::istream& input,const std::string& selected,bool all){
    std::string payload;char c;while(input.get(c)){if(payload.size()>=4095)throw std::runtime_error("Too many screenshot folders");payload+=c;}
    pugi::xml_document document;if(!document.load_buffer(payload.data(),payload.size()) || !document.child("screenshots"))throw std::runtime_error("Invalid screenshot request");
    std::set<fs::path> roots;
    for(const auto node:document.child("screenshots").children("root")){
        std::error_code error;const auto path=fs::canonical(node.attribute("path").value(),error);
        if(!error && fs::is_directory(path))roots.insert(path);
    }
    fs::path target;
    if(!all){
        const fs::path requested(selected);std::error_code error;
        const auto parent=fs::canonical(requested.parent_path(),error);
        if(error || !requested.is_absolute() || !roots.count(parent) || !png(requested.filename().string()))throw std::runtime_error("Screenshot is outside the gallery");
        target=parent/requested.filename();
    }
    unsigned count=0;
    for(const auto& root:roots){
        if(!all && target.parent_path()!=root)continue;
        const int fd=open(root.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);if(fd<0)throw std::runtime_error("Screenshot folder unavailable");
        struct Close{int value;~Close(){close(value);}} close{fd};
        if(!all){if(erase(fd,target.filename().string()))++count;}
        else{
            DIR* raw=fdopendir(dup(fd));if(!raw)throw std::runtime_error("Cannot read screenshot folder");
            std::unique_ptr<DIR,decltype(&closedir)> entries(raw,closedir);
            for(;;){errno=0;auto* entry=readdir(raw);if(!entry){if(errno)throw std::runtime_error("Cannot read screenshot folder");break;}
                const std::string name=entry->d_name;if(png(name) && erase(fd,name))++count;
            }
        }
        if(fsync(fd)!=0 && errno!=EINVAL)throw std::runtime_error("Cannot sync screenshot folder");
    }
    result.append_attribute("removed")=count;
}
}
