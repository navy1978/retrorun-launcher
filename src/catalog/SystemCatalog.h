#pragma once
#include <array>
#include <string_view>

enum class FirmwarePolicy { None, OptionalBootRom, ExternalRecommended, RegionalRequired, HleFallback };

struct CatalogSystem {
    std::string_view id, core, database;
    bool disc;
    FirmwarePolicy firmware=FirmwarePolicy::None;
};
// Reviewed shipped profile, not a claim that every historical RetroRun core is
// tested on this device. Alternative/user cores retain their actual identity.
inline constexpr std::array<CatalogSystem,13> systemCatalog{{
    {"gb","gambatte_libretro.so","Nintendo - Game Boy",false,FirmwarePolicy::OptionalBootRom},
    {"gbc","gambatte_libretro.so","Nintendo - Game Boy Color",false,FirmwarePolicy::OptionalBootRom},
    {"gba","mgba_libretro.so","Nintendo - Game Boy Advance",false,FirmwarePolicy::OptionalBootRom},
    {"nes","fceumm_libretro.so","Nintendo - Nintendo Entertainment System",false},
    {"snes","snes9x2010_libretro.so","Nintendo - Super Nintendo Entertainment System",false},
    {"megadrive","genesis_plus_gx_libretro.so","Sega - Mega Drive - Genesis",false},
    {"mastersystem","genesis_plus_gx_libretro.so","Sega - Master System - Mark III",false},
    {"gamegear","genesis_plus_gx_libretro.so","Sega - Game Gear",false},
    {"sega32x","picodrive_libretro.so","Sega - 32X",false},
    {"atari2600","stella_libretro.so","Atari - 2600",false},
    {"psx","pcsx_rearmed_libretro.so","Sony - PlayStation",true,FirmwarePolicy::ExternalRecommended},
    {"segacd","genesis_plus_gx_libretro.so","Sega - Mega-CD - Sega CD",true,FirmwarePolicy::RegionalRequired},
    {"dreamcast","flycast2022_libretro.so","Sega - Dreamcast",true,FirmwarePolicy::HleFallback}
}};
inline const CatalogSystem* catalogSystem(std::string_view id) {
    for (const auto& entry:systemCatalog) if (entry.id==id) return &entry;
    return nullptr;
}
