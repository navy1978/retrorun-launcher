#pragma once
#include <map>
#include <string>
#include <stdexcept>
#include <filesystem>
#include <vector>
// Only core-specific search/BIOS policy lives here. The DAT/archive/cache engine
// does not infer a core from a launcher system name or ROM directory.
struct CoreRules {
    bool sevenZip=false,systemArchives=false,implicitBiosAlternatives=false;
    std::vector<std::filesystem::path> systemRoots(const std::filesystem::path& bios)const{
        return systemArchives?std::vector<std::filesystem::path>{bios/"fbneo",bios}:std::vector<std::filesystem::path>{};
    }
    static CoreRules forCore(const std::string& name){
        if(name=="fbneo_libretro.so")return {true,true,true};
        if(name=="mame2003_plus_libretro.so")return {};
        throw std::runtime_error("Selected core has no arcade validation profile");
    }
    std::string unsupportedConfiguration(const std::map<std::string,std::string>& values)const{
        const auto patched=values.find("fbneo-allow-patched-romsets");
        if(implicitBiosAlternatives && patched!=values.end() && patched->second=="enabled")return "Patched FBNeo romsets bypass CRC validation; standard DAT validation unavailable";
        const auto selected=values.find("mame2003-plus_neogeo_bios");
        if(!implicitBiosAlternatives && selected!=values.end() && selected->second!="default")return "A forced BIOS variant is configured; automatic BIOS selection cannot be certified";
        return {};
    }
};
