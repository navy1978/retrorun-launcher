#include "SystemInfo.h"
#include "DeviceStatus.h"
#include <ctime>
#include <fstream>
#include <sstream>
#include <sys/utsname.h>

#ifndef RETRORUN_LAUNCHER_VERSION
#define RETRORUN_LAUNCHER_VERSION "development"
#endif

namespace {
std::string firstLine(const std::filesystem::path& path)
{
    std::ifstream file(path);
    std::string value;
    std::getline(file,value);
    if (value.size() > 512) value.resize(512);
    while (!value.empty() && (value.back()=='\0' || value.back()=='\r')) value.pop_back();
    return value;
}
std::string osVersion()
{
    std::ifstream file("/etc/os-release");
    std::string line;
    while (std::getline(file,line)) {
        if (line.rfind("PRETTY_NAME=",0)==0) {
            auto value=line.substr(12);
            if (value.size()>=2 && value.front()=='"' && value.back()=='"') value=value.substr(1,value.size()-2);
            return value;
        }
    }
#ifdef __APPLE__
    return "macOS (development host)";
#else
    return "Not available";
#endif
}
}

std::vector<std::string> readSystemInformation(const std::filesystem::path& componentDirectory)
{
    utsname kernel{};
    const bool haveKernel=uname(&kernel)==0;
    std::string model=firstLine("/proc/device-tree/model");
    if (model.empty()) model=firstLine("/sys/firmware/devicetree/base/model");
    if (model.empty()) model=haveKernel ? kernel.machine : "Not available";
    std::string frontend=firstLine("/usr/share/retrorun-os/retrorun-version");
    if (frontend.empty()) frontend=firstLine(componentDirectory/"retrorun-version");
    if (frontend.empty()) frontend="Not available";
    std::vector<std::string> info{
        "Console: "+model,
        "OS: "+osVersion(),
        "RetroRun Launcher: " RETRORUN_LAUNCHER_VERSION,
        "RetroRun FE: "+frontend
    };
    if (haveKernel) {
        info.emplace_back(std::string("Kernel: ")+kernel.sysname+" "+kernel.release);
        info.emplace_back(std::string("Architecture: ")+kernel.machine);
    }
    std::ifstream memory("/proc/meminfo");
    std::string line;
    while (std::getline(memory,line)) {
        if (line.rfind("MemTotal:",0)!=0) continue;
        std::istringstream number(line.substr(9));
        unsigned long long kib=0;
        if (number>>kib) info.emplace_back("RAM: "+std::to_string(kib/1024)+" MiB available to the OS");
        break;
    }
    return info;
}

QuickInfoStatus readQuickInfoStatus()
{
    const auto device=readDeviceStatus();
    QuickInfoStatus info;
    info.batteryPercent=device.batteryPercent;
    info.charging=device.charging;
    info.ipAddress=device.wifiAddress;
    const auto now=std::time(nullptr);
    std::tm local{};
    if (localtime_r(&now,&local)) {
        char value[16]{};
        std::strftime(value,sizeof(value),"%H:%M",&local);
        info.localTime=value;
        std::strftime(value,sizeof(value),"%Y-%m-%d",&local);
        info.localDate=value;
    }
    return info;
}
