#pragma once
#include <array>
#include <string_view>

enum class FirmwarePolicy { None, OptionalBootRom, ExternalRecommended, RegionalRequired, HleFallback,SaturnRequired,NaomiRequired,AtomiswaveRequired };

struct CatalogSystem {
    std::string_view id, core, database;
    bool disc;
    FirmwarePolicy firmware=FirmwarePolicy::None;
    bool nativeArchive=false;
    std::array<std::string_view,4> alternatives{};
};
// Reviewed shipped profile, not a claim that every historical RetroRun core is
// tested on this device. Alternative/user cores retain their actual identity.
inline constexpr std::array<CatalogSystem,30> systemCatalog{{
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
    {"dreamcast","flycast2022_libretro.so","Sega - Dreamcast",true,FirmwarePolicy::HleFallback,false,{"flycast_libretro.so","flycast2021_libretro.so","flycast2021le_libretro.so"}},
    {"saturn","yabasanshiro_libretro.so","Sega - Saturn",true,FirmwarePolicy::SaturnRequired,false,{"yabadabadoo_libretro.so"}},
    {"n64","parallel_n64_libretro.so","Nintendo - Nintendo 64",false},
    {"psp","ppsspp_libretro.so","Sony - PlayStation Portable",true},
    {"naomi","flycast2022_libretro.so","Sega - Naomi",false,FirmwarePolicy::NaomiRequired,true,{"flycast_libretro.so","flycast2021_libretro.so","flycast2021le_libretro.so"}},
    {"atomiswave","flycast2022_libretro.so","Atomiswave",false,FirmwarePolicy::AtomiswaveRequired,true,{"flycast_libretro.so","flycast2021_libretro.so","flycast2021le_libretro.so"}},
    {"atarijaguar","virtualjaguar_libretro.so","Atari - Jaguar",false},
    {"dos","dosbox_pure_libretro.so","DOS",false,FirmwarePolicy::None,true},
    // Metadata coverage is independent of the launch core. Keep the broad
    // Arcade provider; the dedicated MAME collection retains its own dataset.
    {"arcade","mame2003_plus_libretro.so","FBNeo - Arcade Games",false,FirmwarePolicy::None,true,{"fbneo_libretro.so"}},
    {"arcade-tate","mame2003_plus_libretro.so","FBNeo - Arcade Games",false,FirmwarePolicy::None,true,{"fbneo_libretro.so"}},
    {"fbneo","fbneo_libretro.so","FBNeo - Arcade Games",false,FirmwarePolicy::None,true,{"mame2003_plus_libretro.so"}},
    {"fbneo-tate","fbneo_libretro.so","FBNeo - Arcade Games",false,FirmwarePolicy::None,true,{"mame2003_plus_libretro.so"}},
    {"mame","mame2003_plus_libretro.so","MAME 2003-Plus",false,FirmwarePolicy::None,true,{"fbneo_libretro.so"}},
    {"neogeo","fbneo_libretro.so","FBNeo - Arcade Games",false,FirmwarePolicy::None,true},
    {"neogeocd","neocd_libretro.so","SNK - Neo Geo CD",true},
    {"ngp","beetle_ngp_libretro.so","SNK - Neo Geo Pocket",false},
    {"ngpc","beetle_ngp_libretro.so","SNK - Neo Geo Pocket Color",false},
    {"virtualboy","beetle_vb_libretro.so","Nintendo - Virtual Boy",false}
}};
inline const CatalogSystem* catalogSystem(std::string_view id) {
    for (const auto& entry:systemCatalog) if (entry.id==id) return &entry;
    return nullptr;
}

inline bool isArcadeSystem(std::string_view id){
    const auto* entry=catalogSystem(id);
    return entry && (entry->database=="MAME 2003-Plus" || entry->database=="FBNeo - Arcade Games");
}
