#include "platform/SystemInfo.h"
#include "config/SharedRuntimeConfig.h"
#include <sstream>
#include <iostream>
#include <stdexcept>
#include <algorithm>
static void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
int main(){try{
    std::istringstream memory("MemTotal: 1024000 kB\nMemFree: 12000 kB\nCached: 120000 kB\nMemAvailable: 640000 kB\n");
    auto value=parseMemoryInformation(memory);
    require(value && value->kind==CapacityKind::Memory && value->total==1024000ull*1024 && value->available==640000ull*1024 && value->used==384000ull*1024,"RAM must use MemAvailable, not just free pages");
    std::istringstream old("MemTotal: 100 kB\nMemFree: 10 kB\nBuffers: 5 kB\nCached: 30 kB\nSReclaimable: 10 kB\nShmem: 5 kB\n");
    require(parseMemoryInformation(old)->available==50*1024,"Older kernels must account for reclaimable cache");
    std::istringstream bad("MemTotal: nope kB\nMemAvailable: 20 kB\n");require(!parseMemoryInformation(bad),"Invalid total must not create invented RAM");
    std::istringstream tooMuch("MemTotal: 100 kB\nMemAvailable: 200 kB\n");require(parseMemoryInformation(tooMuch)->used==0,"RAM counters must saturate");
    std::istringstream mounts(
        "1 0 0:1 / /proc rw - proc proc rw\n"
        "2 0 179:2 / /storage rw - ext4 /dev/mmcblk0p2 rw\n"
        "3 0 179:3 / /storage/roms rw - exfat /dev/mmcblk0p3 rw\n"
        "4 0 179:3 / /games rw - exfat /dev/mmcblk0p3 rw\n"
        "5 0 179:3 /gb /some/gameboy rw - exfat /dev/mmcblk0p3 rw\n"
        "6 0 179:1 / /flash ro - vfat /dev/mmcblk0p1 ro\n"
        "7 0 0:5 / /run rw - tmpfs tmpfs rw\n"
        "8 0 8:1 / /media/My\\040Disk rw - ext4 /dev/sda1 rw\n"
        "malformed\n");
    const auto disks=parseStorageMounts(mounts);
    require(std::any_of(disks.begin(),disks.end(),[](const auto& d){return d.path=="/storage/roms";}),"A later bind alias must not replace the primary mount name");
    require(disks.size()==4,"Storage must omit virtual filesystems and duplicate/subdirectory bind mounts");
    require(std::any_of(disks.begin(),disks.end(),[](const auto& d){return d.path=="/flash" && d.readOnly;}),"Read-only storage must be identified");
    require(std::any_of(disks.begin(),disks.end(),[](const auto& d){return d.path=="/media/My Disk";}),"Mount escapes must be decoded");
    auto native=readCapacityInformation();for(const auto& c:native)require(c.total && c.used<=c.total && c.available<=c.total,"Native capacity counters invalid");
    const auto version=readSystemInformation(".","1.0.0-rc.1");
    require(std::find(version.begin(),version.end(),"RetroRun Launcher: 1.0.0-rc.1")!=version.end(),"Frontend version must be supplied across the backend boundary");
    SystemInfoService info;const auto games=info.information(".",std::filesystem::temp_directory_path());
    require(std::count_if(games.capacities.begin(),games.capacities.end(),[](const auto& c){return c.kind==CapacityKind::Storage;})==1 &&
        games.capacities.back().label=="Games","System Info must show only the game storage capacity alongside RAM");
    System one;one.retroRun=RetroRunConfig{};one.retroRun->config="./retrorun.cfg";auto two=one;two.retroRun->config="other/../retrorun.cfg";
    require(sharedRuntimeConfiguration({one,two},"/tmp")=="/tmp/retrorun.cfg","Equivalent shared paths must resolve identically");
    two.retroRun->config="other.cfg";bool rejected=false;try{sharedRuntimeConfiguration({one,two},"/tmp");}catch(...){rejected=true;}
    require(rejected,"Unrelated runtime configurations must not be silently combined");
    std::cout<<"Native capacities, memory accounting, mount filtering and shared configuration policy passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
