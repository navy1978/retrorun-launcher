#include "SystemInfo.h"
#include "DeviceStatus.h"
#include <ctime>
#include <fstream>
#include <sstream>
#include <sys/utsname.h>
#include <sys/statvfs.h>
#include <algorithm>
#include <limits>
#ifdef __APPLE__
#include <sys/mount.h>
#include <sys/sysctl.h>
#include <mach/mach.h>
#endif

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
    return info;
}

QuickInfoStatus readQuickInfoStatus(bool clock24Hour,DateFormat dateFormat)
{
    const auto device=readDeviceStatus();
    QuickInfoStatus info;
    info.batteryPercent=device.batteryPercent;
    info.charging=device.charging;
    info.ipAddress=device.wifiAddress;
    const auto now=std::time(nullptr);
    std::tm local{};
    if (localtime_r(&now,&local)) {
        info.localTime=displayTime(local,clock24Hour);
        info.localDate=displayDate(local,dateFormat);
    }
    return info;
}

std::optional<CapacityInfo> parseMemoryInformation(std::istream& input)
{
    std::uint64_t total=0,available=0,free=0,buffers=0,cached=0,reclaimable=0,shared=0;
    bool haveAvailable=false;std::string line;
    while(std::getline(input,line)){
        std::istringstream fields(line);std::string name,unit;std::uint64_t value=0;
        if(!(fields>>name>>value>>unit) || unit!="kB" || value>std::numeric_limits<std::uint64_t>::max()/1024)continue;
        value*=1024;
        if(name=="MemTotal:")total=value;
        else if(name=="MemAvailable:"){available=value;haveAvailable=true;}
        else if(name=="MemFree:")free=value;
        else if(name=="Buffers:")buffers=value;
        else if(name=="Cached:")cached=value;
        else if(name=="SReclaimable:")reclaimable=value;
        else if(name=="Shmem:")shared=value;
    }
    if(!total)return {};
    if(!haveAvailable){
        // Older kernels: saturate before summing and exclude shared memory.
        available=0;
        for(auto value:{free,buffers,cached,reclaimable})available+=std::min(value,total-available);
        available-=std::min(available,shared);
    }
    available=std::min(available,total);
    return CapacityInfo{"RAM",total,total-available,available,false,CapacityKind::Memory};
}

namespace {
std::string unescapeMount(const std::string& value){
    std::string out;
    for(std::size_t i=0;i<value.size();++i){
        if(value[i]=='\\' && i+3<value.size() && value[i+1]>='0' && value[i+1]<='7' && value[i+2]>='0' && value[i+2]<='7' && value[i+3]>='0' && value[i+3]<='7'){
            out+=char((value[i+1]-'0')*64+(value[i+2]-'0')*8+value[i+3]-'0');i+=3;
        }else out+=value[i];
    }
    return out;
}
bool diskFilesystem(const std::string& type){
    for(const auto* allowed:{"ext2","ext3","ext4","exfat","vfat","f2fs","btrfs","xfs","squashfs","ntfs","ntfs3","fuseblk","apfs","hfs"})if(type==allowed)return true;
    return false;
}
std::optional<CapacityInfo> storageCapacity(const StorageMount& mount){
    struct statvfs status{};
    if(statvfs(mount.path.c_str(),&status)!=0 || !status.f_blocks)return {};
    const auto block=std::uint64_t(status.f_frsize?status.f_frsize:status.f_bsize);
    if(!block || status.f_blocks>std::numeric_limits<std::uint64_t>::max()/block)return {};
    const auto total=std::uint64_t(status.f_blocks)*block;
    const auto free=std::min<std::uint64_t>(status.f_bfree,status.f_blocks)*block;
    const auto available=std::min<std::uint64_t>(status.f_bavail,status.f_blocks)*block;
    return CapacityInfo{mount.path,total,total-free,available,mount.readOnly || bool(status.f_flag&ST_RDONLY)};
}
}

std::vector<StorageMount> parseStorageMounts(std::istream& input)
{
    std::vector<StorageMount> result;std::string line;
    while(result.size()<64 && std::getline(input,line)){
        if(line.size()>16384)continue;
        std::istringstream fields(line);std::string id,parent,device,root,path,options,token,type,source;
        if(!(fields>>id>>parent>>device>>root>>path>>options))continue;
        while(fields>>token && token!="-"){}
        if(token!="-" || !(fields>>type>>source) || !diskFilesystem(type))continue;
        // Bind mounts expose the same capacity; retain its actual filesystem root.
        // Subdirectory aliases must never replace the primary partition name.
        if(root!="/")continue;
        StorageMount mount{device,unescapeMount(path),type,(options+",").rfind("ro,",0)==0};
        auto same=std::find_if(result.begin(),result.end(),[&](const StorageMount& other){return other.device==device;});
        if(same==result.end())result.push_back(std::move(mount));
    }
    std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){return a.path<b.path;});
    return result;
}

std::vector<CapacityInfo> readCapacityInformation()
{
    std::vector<CapacityInfo> result;
#ifdef __linux__
    std::ifstream memory("/proc/meminfo");
    if(const auto value=parseMemoryInformation(memory))result.push_back(*value);
    std::ifstream mountinfo("/proc/self/mountinfo");
    for(const auto& mount:parseStorageMounts(mountinfo))if(const auto value=storageCapacity(mount))result.push_back(*value);
#elif defined(__APPLE__)
    std::uint64_t total=0;std::size_t length=sizeof(total);vm_statistics64_data_t vm{};
    mach_msg_type_number_t count=HOST_VM_INFO64_COUNT;vm_size_t page=0;const auto host=mach_host_self();
    if(sysctlbyname("hw.memsize",&total,&length,nullptr,0)==0 && total && host_page_size(host,&page)==KERN_SUCCESS &&
       host_statistics64(host,HOST_VM_INFO64,reinterpret_cast<host_info64_t>(&vm),&count)==KERN_SUCCESS){
        const auto available=std::min(total,(std::uint64_t(vm.free_count)+vm.inactive_count)*page);
        result.push_back({"RAM",total,total-available,available,false,CapacityKind::Memory});
    }
    mach_port_deallocate(mach_task_self(),host);
    struct statfs* mounts=nullptr;const int n=getmntinfo(&mounts,MNT_NOWAIT);
    for(int i=0;i<n && result.size()<64;++i){
        const auto& mount=mounts[i];const std::string path=mount.f_mntonname;
        // Show user data and external volumes, not macOS auxiliary APFS volumes.
        if(path!="/" && path!="/System/Volumes/Data" && path.rfind("/Volumes/",0)!=0)continue;
        if(!diskFilesystem(mount.f_fstypename))continue;
        if(const auto value=storageCapacity({mount.f_mntfromname,path,mount.f_fstypename,bool(mount.f_flags&MNT_RDONLY)}))result.push_back(*value);
    }
#endif
    return result;
}

SystemInformation SystemInfoService::information(const std::filesystem::path& directory,const std::filesystem::path& gamesDirectory)
{
    if(staticFields_.empty())for(const auto& line:readSystemInformation(directory)){
        const auto at=line.find(": ");
        staticFields_.push_back({line.substr(0,at),at==std::string::npos?"":line.substr(at+2)});
    }
    auto capacities=readCapacityInformation();
    capacities.erase(std::remove_if(capacities.begin(),capacities.end(),[](const auto& item){return item.kind==CapacityKind::Storage;}),capacities.end());
    if(!gamesDirectory.empty())if(auto games=storageCapacity({"",gamesDirectory.string(),"",false})){
        games->label="Games";capacities.push_back(*games);
    }
    return {staticFields_,std::move(capacities)};
}
QuickInfoStatus SystemInfoService::quickStatus(bool clock24Hour,DateFormat format) const
{
    return readQuickInfoStatus(clock24Hour,format);
}
