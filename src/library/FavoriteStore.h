#pragma once
#include "model/Game.h"
#include <filesystem>
#include <map>
#include <string>
#include <string_view>

// Launcher-owned overrides; original gamelist.xml favorites remain the fallback.
// No filesystem access in isFavorite(). Saves are explicit and atomic.
class FavoriteStore {
public:
    void load(const std::filesystem::path& file);
    bool isFavorite(const std::string& system,const Game& game) const;
    void toggle(const std::string& system,const Game& game);
private:
    using Key=std::pair<std::string,std::string>;
    std::filesystem::path file_;
    struct KeyLess {
        using is_transparent=void;
        bool operator()(const std::pair<std::string_view,std::string_view>& a,
                        const std::pair<std::string_view,std::string_view>& b) const { return a<b; }
    };
    std::map<Key,bool,KeyLess> overrides_;
};
