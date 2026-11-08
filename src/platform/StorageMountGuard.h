#pragma once
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <string>

// Fixed OS roots only. On-demand operations revalidate the actual mount so an
// absent card cannot turn a stale mountpoint into writable boot-card storage.
inline void requireGameStorageMount(const std::filesystem::path& requested,bool writing=false,
                                    const std::filesystem::path& table="/proc/mounts"){
#ifdef __linux__
    const auto path=requested.lexically_normal().string();std::string root;
    const std::string secondary="/storage/roms-sd2/";
    if(path=="/storage/roms-sd2")throw std::runtime_error("Choose a mounted game card");
    if(path=="/storage/roms"||path.rfind("/storage/roms/",0)==0)root="/storage/roms";
    else if(path.rfind(secondary,0)==0){
        const auto cid=path.substr(secondary.size(),path.find('/',secondary.size())-secondary.size());
        if(cid.size()!=32||cid.find_first_not_of("0123456789abcdefABCDEF")!=std::string::npos)throw std::runtime_error("Invalid game card identity");
        root=secondary+cid;
    }
    if(root.empty())return;
    std::ifstream mounts(table);std::string line;
    while(std::getline(mounts,line)){
        std::istringstream row(line);std::string device,where,type,options;if(!(row>>device>>where>>type>>options)||where!=root)continue;
        if(writing&&(','+options+',').find(",rw,")==std::string::npos)throw std::runtime_error("Game card is read-only");
        return;
    }
    throw std::runtime_error("Game card is no longer mounted");
#else
    (void)requested;(void)writing;(void)table;
#endif
}
