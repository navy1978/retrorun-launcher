#include "ScreenshotCatalog.h"
#include <algorithm>
#include <cctype>
#include <queue>
#include <set>
#include <sys/stat.h>

namespace {
bool newer(const ScreenshotEntry& a,const ScreenshotEntry& b) {
    return a.modified!=b.modified?a.modified>b.modified:a.path<b.path;
}
}
ScreenshotCatalog ScreenshotCatalog::scan(const std::vector<std::filesystem::path>& roots) {
    ScreenshotCatalog result;std::set<std::filesystem::path> visited;std::size_t examined=0;
    std::priority_queue<ScreenshotEntry,std::vector<ScreenshotEntry>,decltype(&newer)> newest(&newer);
    for(const auto& requested:roots) {
        std::error_code error;const auto root=std::filesystem::canonical(requested,error);
        if(error){result.unavailable=true;continue;}
        if(!visited.insert(root).second)continue;
        std::filesystem::directory_iterator it(root,error),end;
        if(error){result.unavailable=true;continue;}
        for(;it!=end;it.increment(error)) {
            if(error){result.unavailable=true;break;}
            if(examined++>=scanLimit){result.limited=true;break;}
            const auto path=it->path();auto extension=path.extension().string();
            std::transform(extension.begin(),extension.end(),extension.begin(),[](unsigned char c){return static_cast<char>(std::tolower(c));});
            if(extension!=".png" || path.filename().string().front()=='.')continue;
            struct stat info{};
            // Files must be regular and remain inside the explicitly selected root.
            // The root itself may be the OS's normal /storage/screenshots symlink.
            if(lstat(path.c_str(),&info)!=0 || !S_ISREG(info.st_mode) || info.st_size<=0 || info.st_size>16*1024*1024)continue;
            newest.push({path,info.st_mtime,static_cast<std::uintmax_t>(info.st_size)});
            if(newest.size()>capacity){newest.pop();result.limited=true;}
        }
        if(error)result.unavailable=true;
        if(examined>scanLimit)break;
    }
    while(!newest.empty()){result.entries.push_back(newest.top());newest.pop();}
    std::sort(result.entries.begin(),result.entries.end(),newer);return result;
}
