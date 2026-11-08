#pragma once
#include "model/System.h"
#include <filesystem>
#include <string>
#include <vector>

struct GameStorage {
    std::string id,label;
    std::filesystem::path root,volumeRoot;
    bool readOnly=false,foreign=false;
};
// OS supplies two stable mount roots. Discovery is called on initialization or
// explicit refresh, never from rendering. Paths can be injected by fixtures.
class GameStorages {
public:
    static std::vector<GameStorage> discover(
        const std::filesystem::path& descriptor="/usr/share/retrorun-os/storage-roots",
        const std::filesystem::path& mounts="/proc/mounts");
    static System project(const System& base,const GameStorage& primary,
                          const GameStorage& games,const GameStorage& bios);
    static std::vector<GameStorage> containingGames(const std::vector<GameStorage>&,
        const std::vector<System>&,const std::filesystem::path& configDirectory);
    static void writeSystems(const std::filesystem::path& original,const std::filesystem::path& target,
        const GameStorage& primary,const GameStorage& games,const GameStorage& bios);
};
