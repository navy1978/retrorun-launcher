#pragma once
#include <filesystem>
#include <unistd.h>

// Prefer a paired development worker, then the installed OS worker. Never
// search PATH: these executables can perform administrative operations.
inline std::filesystem::path companionExecutable(const std::filesystem::path& directory,const char* name,const std::filesystem::path& installed="/usr/bin"){
    for(const auto& path:{directory/name,installed/name}){
        std::error_code error;
        if(std::filesystem::is_regular_file(path,error) && ::access(path.c_str(),X_OK)==0)return path;
    }
    return directory/name; // Keep the explicit unavailable-service error.
}
