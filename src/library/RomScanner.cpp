#include "RomScanner.h"
#include <algorithm>
#include <cctype>
#include <iostream>

std::vector<Game> RomScanner::scan(
    const System& system,
    const std::filesystem::path& configDirectory) const
{
    std::filesystem::path romPath(system.path);

    if (romPath.string().rfind("~/", 0) == 0) {
        const char* home = std::getenv("HOME");
        if (home) romPath = std::filesystem::path(home) / romPath.string().substr(2);
    } else if (romPath.is_relative()) {
        romPath = configDirectory / romPath;
    }

    romPath = romPath.lexically_normal();

    std::vector<Game> games;
    std::error_code ec;

    if (!std::filesystem::exists(romPath, ec)) {
        std::cerr << "ROM directory not found: " << romPath << std::endl;
        return games;
    }

    for (const auto& entry : std::filesystem::directory_iterator(romPath, ec)) {
        if (ec) break;
        if (!entry.is_regular_file()) continue;
        if (!extensionMatches(entry.path(), system.extensions)) continue;

        Game game;
        game.path = entry.path().string();
        game.name = entry.path().stem().string();
        games.push_back(std::move(game));
    }

    std::sort(games.begin(), games.end(),
              [](const Game& a, const Game& b) {
                  return lower(a.name) < lower(b.name);
              });

    return games;
}

bool RomScanner::extensionMatches(
    const std::filesystem::path& path,
    const std::vector<std::string>& extensions)
{
    const std::string ext = lower(path.extension().string());

    for (std::string allowed : extensions) {
        allowed = lower(allowed);
        if (allowed == ext) return true;
    }
    return false;
}

std::string RomScanner::lower(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
                   [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return value;
}
