#pragma once
#include <cstdlib>
#include <string_view>
inline bool wheelVolumeDevice(){
    const char* name=std::getenv("DEVICE_NAME");
    return name && (std::string_view(name)=="RG351P" || std::string_view(name)=="RG351M");
}
