#include "FavoriteCollection.h"

std::vector<FavoriteEntry> collectFavorites(GameLibrary& library,const FavoriteStore& store,
    const std::vector<System>& systems,const std::filesystem::path& configDirectory)
{
    std::vector<FavoriteEntry> result;
    for (const auto& system:systems) {
        const auto snapshot=library.games(system,configDirectory);
        for (const auto& game:*snapshot) {
            if (store.isFavorite(system.name,game)) {
                result.push_back({system.name,game});
                result.back().game.favorite=true;
            }
        }
    }
    return result;
}
