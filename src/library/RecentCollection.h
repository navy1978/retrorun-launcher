#pragma once
#include "RecentGames.h"
#include "GameLibrary.h"
#include <utility>

// Resolve only systems referenced by history, through the existing cache.
// No parallel metadata index, eager artwork or filesystem scan of other systems.
std::vector<std::pair<std::string,Game>> collectRecentGames(const std::vector<RecentGame>& recent,
    GameLibrary& library,const std::vector<System>& systems,const std::filesystem::path& configDirectory);
