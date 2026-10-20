#include "RecentCollection.h"
#include <optional>
#include <unordered_map>

std::vector<std::pair<std::string,Game>> collectRecentGames(const std::vector<RecentGame>& recent,
    GameLibrary& library,const std::vector<System>& systems,const std::filesystem::path& configDirectory) {
    std::vector<std::optional<Game>> found(recent.size());
    for(const auto& system:systems) {
        std::unordered_map<std::string_view,std::size_t> wanted;
        for(std::size_t i=0;i<recent.size();++i)if(recent[i].system==system.name)wanted.emplace(recent[i].path,i);
        if(wanted.empty())continue;
        const auto snapshot=library.games(system,configDirectory);
        for(const auto& game:*snapshot) {
            const auto target=wanted.find(game.path);
            if(target!=wanted.end())found[target->second]=game;
        }
    }
    std::vector<std::pair<std::string,Game>> result;
    for(std::size_t i=0;i<recent.size();++i)if(found[i])result.emplace_back(recent[i].system,std::move(*found[i]));
    return result;
}
