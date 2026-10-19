#include "RomScanner.h"
#include "config/GamelistParser.h"
#include <algorithm>
#include <cctype>
#include <cstdlib>
#include <iostream>

bool RomScanner::hasGames(const System& system, const std::filesystem::path& configDirectory)
{
    std::error_code error;
    const auto path = resolveRomPath(system, configDirectory);
    std::filesystem::directory_iterator it(path, error), end;
    while (!error && it != end) {
        if (extensionMatches(it->path(), system.extensions) && it->is_regular_file(error)) return true;
        it.increment(error);
    }
    return false;
}

std::size_t RomScanner::countGames(const System& system,const std::filesystem::path& configDirectory)
{
    const auto path=resolveRomPath(system,configDirectory);
    std::error_code error;
    std::filesystem::directory_iterator it(path,error),end;
    if (error) throw std::filesystem::filesystem_error("Cannot count ROMs",path,error);
    std::size_t count=0;
    while (it!=end) {
        if (extensionMatches(it->path(),system.extensions)) {
            const bool regular=it->is_regular_file(error);
            if (error) throw std::filesystem::filesystem_error("Cannot inspect ROM",it->path(),error);
            if (regular) ++count;
        }
        it.increment(error);
        if (error) throw std::filesystem::filesystem_error("Cannot count ROMs",path,error);
    }
    return count;
}

std::vector<Game> RomScanner::scan(
    const System& system,
    const std::filesystem::path& configDirectory, bool loadMetadata) const
{
    const auto romPath = resolveRomPath(system, configDirectory);

    std::vector<Game> games;
    std::error_code ec;

    if (!std::filesystem::exists(romPath, ec)) {
        std::cerr << "ROM directory not found: " << romPath << std::endl;
        return games;
    }

    GamelistParser parser;
    const auto metadata = loadMetadata ? parser.parse(romPath / "gamelist.xml") : GamelistParser::MetadataMap{};

    for (const auto& entry : std::filesystem::directory_iterator(romPath, ec)) {
        if (ec) break;
        if (!entry.is_regular_file()) continue;
        if (!extensionMatches(entry.path(), system.extensions)) continue;

        Game game;
        game.path = std::filesystem::absolute(entry.path())
                        .lexically_normal().string();
        game.name = entry.path().stem().string();

        const auto it = metadata.find(game.path);
        if (it != metadata.end()) {
            const Game& meta = it->second;

            if (!meta.name.empty()) game.name = meta.name;
            game.description = meta.description;
            game.image = meta.image;
            game.marquee = meta.marquee;
            game.video = meta.video;
            game.developer = meta.developer;
            game.publisher = meta.publisher;
            game.genre = meta.genre;
            game.players = meta.players;
            game.releaseDate = meta.releaseDate;
            game.rating = meta.rating;
            game.playCount = meta.playCount;
            game.favorite = meta.favorite;
        }

        games.push_back(std::move(game));
    }

    std::sort(games.begin(), games.end(),
        [](const Game& a, const Game& b) {
            return lower(a.name) < lower(b.name);
        });

    return games;
}

std::filesystem::path RomScanner::resolveRomPath(
    const System& system,
    const std::filesystem::path& configDirectory)
{
    std::filesystem::path romPath(system.path);

    if (romPath.string().rfind("~/", 0) == 0) {
        const char* home = std::getenv("HOME");
        if (home) {
            romPath = std::filesystem::path(home) /
                      romPath.string().substr(2);
        }
    } else if (romPath.is_relative()) {
        romPath = configDirectory / romPath;
    }

    return std::filesystem::absolute(romPath).lexically_normal();
}

bool RomScanner::extensionMatches(
    const std::filesystem::path& path,
    const std::vector<std::string>& extensions)
{
    const std::string ext = lower(path.extension().string());

    for (std::string allowed : extensions) {
        allowed = lower(allowed);
        if (allowed == ext) {
            return true;
        }
    }

    return false;
}

std::string RomScanner::lower(std::string value)
{
    std::transform(value.begin(), value.end(), value.begin(),
        [](unsigned char c) {
            return static_cast<char>(std::tolower(c));
        });
    return value;
}
