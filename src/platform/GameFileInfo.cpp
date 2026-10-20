#include "GameFileInfo.h"
#include <sys/stat.h>
#include <cctype>
GameFileInfo readGameFileInfo(const std::filesystem::path& file){
    GameFileInfo info;info.filename=file.filename().string();info.format=file.extension().string();
    if(!info.format.empty())info.format.erase(0,1);
    for(auto& c:info.format)c=static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    struct stat data{};
    if(stat(file.c_str(),&data)==0 && S_ISREG(data.st_mode) && data.st_size>=0){
        info.bytes=static_cast<std::uintmax_t>(data.st_size);
        if(data.st_blocks>=0)info.allocatedBytes=static_cast<std::uintmax_t>(data.st_blocks)*512;
    }return info;
}
