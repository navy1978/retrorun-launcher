#pragma once
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <fstream>
#include <iterator>
#include <string>
#include <string_view>

struct DeviceCapabilities {
    unsigned sdSlots=0; // Unknown models never enable physical-card preparation.
    bool secondarySdSlot()const{return sdSlots>=2;}
    bool singleSdSlot()const{return sdSlots==1;}
};
inline DeviceCapabilities deviceCapabilitiesForModel(std::string_view model){
    std::string name;for(unsigned char c:model)if(c && !std::isspace(c))name+=static_cast<char>(std::toupper(c));
    if(name.compare(0,8,"ANBERNIC")==0)name.erase(0,8);
    if(name=="RG351P" || name=="RG351M")return {1};
    for(const auto* dual:{"RG351MP","RG351V","RG353M","RG353P","RG353PS","RG353V","RG353VS","RG503","RG552"})
        if(name==dual)return {2};
    return {};
}
inline DeviceCapabilities currentDeviceCapabilities(){
    if(const char* model=std::getenv("DEVICE_NAME");model && *model)return deviceCapabilitiesForModel(model);
    static const auto detected=[](){
        std::ifstream model("/proc/device-tree/model",std::ios::binary);
        return deviceCapabilitiesForModel(std::string(std::istreambuf_iterator<char>(model),{}));
    }();
    return detected;
}
