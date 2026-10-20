#include "GameFileInfo.h"
#include <sys/stat.h>
#include <cctype>
#include <chrono>
#include <limits>
GameFileInfo readGameFileInfo(const std::filesystem::path& file,const std::filesystem::path& romRoot){
    GameFileInfo info;info.filename=file.filename().string();info.format=file.extension().string();
    if(!info.format.empty())info.format.erase(0,1);
    for(auto& c:info.format)c=static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    struct stat data{};
    if(stat(file.c_str(),&data)==0 && S_ISREG(data.st_mode) && data.st_size>=0){
        info.bytes=static_cast<std::uintmax_t>(data.st_size);
        if(data.st_blocks>=0)info.allocatedBytes=static_cast<std::uintmax_t>(data.st_blocks)*512;
    }
    // A game subfolder is meaningful only relative to its configured ROM root.
    // Never total the root library, follow child links or scan while rendering.
    if(romRoot.empty())return info;
    namespace fs=std::filesystem;
    std::error_code error;
    const auto root=fs::canonical(romRoot,error);if(error)return info;
    const auto parent=fs::canonical(file.parent_path(),error);if(error || parent==root)return info;
    const auto relative=parent.lexically_relative(root);
    if(relative.empty() || *relative.begin()=="..")return info;
    info.folder=parent;
    fs::recursive_directory_iterator iterator(parent,fs::directory_options::none,error),end;
    if(error)return info;
    info.folderBytes=0;
    const auto started=std::chrono::steady_clock::now();
    std::size_t entries=0;
    while(iterator!=end){
        if(++entries>4096 || std::chrono::steady_clock::now()-started>std::chrono::milliseconds(250)){
            info.folderPartial=true;break;
        }
        struct stat entry{};
        if(lstat(iterator->path().c_str(),&entry)!=0){info.folderPartial=true;iterator.disable_recursion_pending();}
        else if(S_ISLNK(entry.st_mode)){info.folderPartial=true;iterator.disable_recursion_pending();}
        else if(S_ISDIR(entry.st_mode) && iterator.depth()>=8){info.folderPartial=true;iterator.disable_recursion_pending();}
        else if(S_ISREG(entry.st_mode) && entry.st_size>=0){
            const auto size=static_cast<std::uintmax_t>(entry.st_size);
            if(size>std::numeric_limits<std::uintmax_t>::max()-*info.folderBytes){info.folderPartial=true;break;}
            *info.folderBytes+=size;
        }
        iterator.increment(error);if(error){info.folderPartial=true;break;}
    }
    return info;
}
