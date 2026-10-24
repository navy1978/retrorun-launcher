#include "FirmwareCheck.h"
#include "catalog/SystemCatalog.h"
#include <algorithm>
#include <cstring>
#include <cctype>
#include <fstream>

namespace {
bool sizedFile(const std::filesystem::path& p,std::uintmax_t bytes){
    std::error_code e;
    if (!std::filesystem::is_regular_file(p,e) || std::filesystem::file_size(p,e)!=bytes || e) return false;
    std::ifstream input(p,std::ios::binary);return bool(input);
}
bool psxBios(const std::filesystem::path& path){
    auto name=path.filename().string();
    for(auto& c:name)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    if (name.find("unirom")!=std::string::npos || !sizedFile(path,512*1024)) return false;
    std::ifstream input(path,std::ios::binary);char code[4]{};input.seekg(1);input.read(code,4);
    if (input && std::memcmp(code,"\x00\x08\x3c\x3f",4)==0) return true;
    char signature[13]{};input.clear();input.seekg(0x12c);input.read(signature,13);
    return input && std::memcmp(signature,"PS compatible",13)==0;
}
}
std::optional<FirmwareWarning> checkFirmware(const LaunchRequest& request,const std::string& system){
    const auto name=request.corePath.filename().string();
    if (name.empty()) return {}; // Trusted legacy commands own their firmware handling.
    const auto* entry=catalogSystem(system);
    if (!entry || (entry->core!=name && std::find(entry->alternatives.begin(),entry->alternatives.end(),name)==entry->alternatives.end())) return {};
    const auto root=request.systemDirectory;
    if (entry->firmware==FirmwarePolicy::ExternalRecommended) {
        // Same size/signature gate as the pinned core; recognizes renamed BIOS.
        std::error_code error;unsigned visited=0;
        for (std::filesystem::directory_iterator it(root,error),end;!error && it!=end && visited<1024;it.increment(error),++visited)
            if (psxBios(it->path())) return {};
        return FirmwareWarning{false,root,"scph5500.bin / scph5501.bin / scph5502.bin (512 KiB)"};
    }
    if (entry->firmware==FirmwarePolicy::RegionalRequired) {
        // A region-specific BIOS is required, not all three simultaneously.
        // The core owns region auto-detection/forced region settings. This
        // preflight detects absence of every usable candidate without guessing
        // the region of compressed content or claiming a cross-region match.
        for (const char* file:{"bios_CD_E.bin","bios_CD_U.bin","bios_CD_J.bin"})
            if (sizedFile(root/file,128*1024)) return {};
        return FirmwareWarning{true,root,"bios_CD_E.bin / bios_CD_U.bin / bios_CD_J.bin (128 KiB)"};
    }
    if(entry->firmware==FirmwarePolicy::SaturnRequired){
        for(const char* file:{"saturn_bios.bin","sega_101.bin","mpr-17933.bin"})if(sizedFile(root/file,512*1024))return {};
        return FirmwareWarning{true,root,"saturn_bios.bin / sega_101.bin / mpr-17933.bin (512 KiB)"};
    }
    if(entry->firmware==FirmwarePolicy::NaomiRequired || entry->firmware==FirmwarePolicy::AtomiswaveRequired){
        const char* name=entry->firmware==FirmwarePolicy::NaomiRequired?"naomi.zip":"awbios.zip";
        std::error_code error;const auto path=root/"dc"/name;
        if(std::filesystem::is_regular_file(path,error) && !error && std::filesystem::file_size(path,error)>=22 && !error){
            std::ifstream input(path,std::ios::binary);char signature[4]{};input.read(signature,4);
            if(input.gcount()==4 && std::memcmp(signature,"PK\x03\x04",4)==0)return {};
        }
        return FirmwareWarning{true,root,std::string("dc/")+name};
    }
    // GB/GBC/GBA boot ROMs and Flycast Dreamcast BIOS are optional/HLE-capable.
    // No mandatory firmware for the other currently provisioned cartridge cores.
    return {};
}
