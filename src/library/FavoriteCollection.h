#pragma once
#include "FavoriteStore.h"
#include "GameLibrary.h"

struct FavoriteEntry {
    std::string system;
    Game game;
};

// Explicit, lazy collection query. Uses existing RAM/disk snapshots one system
// at a time; retains only favorite metadata, never another full library index.
std::vector<FavoriteEntry> collectFavorites(GameLibrary& library,const FavoriteStore& store,
    const std::vector<System>& systems,const std::filesystem::path& configDirectory);
