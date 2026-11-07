#include "RomScanner.h"
#include "FreeGameIndex.h"
#include "catalog/SystemCatalog.h"
#include "config/GamelistParser.h"
#include <algorithm>
#include <chrono>
#include <cctype>
#include <cstdlib>
#include <iostream>
#include <unordered_map>

namespace fs=std::filesystem;
namespace {
// Disc dumps commonly keep CUE/GDI and their tracks together. Never follow
// directory symlinks; keep traversal bounded and ignore artwork/cache folders.
template<class Visit> bool visitRoms(const System& system, const std::filesystem::path& root, Visit visit)
{
    namespace fs = std::filesystem;
    const auto* profile = catalogSystem(system.name);
    const bool recursive = profile && profile->disc;
    pugi::xml_document managed;const bool freeGames=free_game_index::load(managed,root);
    std::error_code managedError;const bool managedFolder=fs::exists(root/"Free Games/.retrorun-free-games.xml",managedError);
    if(freeGames)for(auto item:managed.child("freeGames").children("game"))if(auto game=free_game_index::game(root,item))if(visit(fs::path(game->path),false))return true;
    auto walk = [&](auto&& self, const fs::path& directory, unsigned depth) -> bool {
        for (const auto& entry : fs::directory_iterator(directory)) {
            const auto name = entry.path().filename().string();
            if(depth==0 && managedFolder && name=="Free Games")continue;
            if (name.empty() || name.front()=='.') continue;
            if (recursive && depth < 4 && !entry.is_symlink() && entry.is_directory()) {
                if (name!="images" && name!="media" && name!="videos" && name!="marquees")
                    if (self(self, entry.path(), depth+1)) return true;
            } else if (entry.is_regular_file() && visit(entry.path(), false)) return true;
        }
        return visit(directory, true);
    };
    return walk(walk, root, 0);
}
}

bool RomScanner::hasGames(const System& system, const std::filesystem::path& configDirectory)
{
    try {
        return visitRoms(system, resolveRomPath(system, configDirectory), [&](const auto& path, bool directory) {
            return !directory && extensionMatches(path, system.extensions);
        });
    } catch (const std::filesystem::filesystem_error&) { return false; }
}

std::size_t RomScanner::countGames(const System& system,const std::filesystem::path& configDirectory)
{
    std::size_t count=0;
    visitRoms(system, resolveRomPath(system,configDirectory), [&](const auto& path, bool directory) {
        if (!directory && extensionMatches(path,system.extensions)) ++count;
        return false;
    });
    return count;
}

std::string RomScanner::directoryRevision(const System& system, const std::filesystem::path& root)
{
    const auto* profile=catalogSystem(system.name);
    std::error_code error;const auto index=root/"Free Games/.retrorun-free-games.xml";
    std::string managedStamp;
    if(fs::is_regular_file(index,error))managedStamp=std::to_string(std::chrono::duration_cast<std::chrono::milliseconds>(fs::last_write_time(index,error).time_since_epoch()).count())+":"+std::to_string(fs::file_size(index,error));
    pugi::xml_document managed;if(free_game_index::load(managed,root))managedStamp+=":"+std::string(managed.child("freeGames").attribute("revision").value());
    if (!profile || !profile->disc) return managedStamp;
    std::vector<std::string> directories;
    visitRoms(system,root,[&](const auto& path,bool directory) {
        if (directory) directories.push_back(path.lexically_relative(root).string()+":"+
            std::to_string(std::chrono::duration_cast<std::chrono::nanoseconds>(std::filesystem::last_write_time(path).time_since_epoch()).count()));
        return false;
    });
    std::sort(directories.begin(),directories.end());
    std::string result="disc-folders-v1"+managedStamp;
    for (const auto& value:directories) { result+='\n';result+=value; }
    return result;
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
    auto metadata = loadMetadata ? parser.parse(romPath / "gamelist.xml") : GamelistParser::MetadataMap{};

    pugi::xml_document managed;std::unordered_map<std::string,Game> freeMetadata;
    if(free_game_index::load(managed,romPath))for(auto item:managed.child("freeGames").children("game"))if(auto game=free_game_index::game(romPath,item)){const auto key=game->path;freeMetadata.emplace(key,std::move(*game));}
    visitRoms(system, romPath, [&](const auto& path, bool directory) {
        if (directory || !extensionMatches(path, system.extensions)) return false;

        auto absolutePath=std::filesystem::absolute(path).lexically_normal().string();
        const auto it=metadata.find(absolutePath);
        // This private parse result is consumed once per discovered ROM. Transfer
        // its strings instead of retaining a second copy until scanning ends.
        Game game=it!=metadata.end()?std::move(it->second):freeMetadata.count(absolutePath)?std::move(freeMetadata[absolutePath]):Game{};
        if(it!=metadata.end())if(auto supplied=freeMetadata.find(absolutePath);supplied!=freeMetadata.end()){
            auto& catalog=supplied->second;if(game.name.empty())game.name=catalog.name;if(game.description.empty())game.description=catalog.description;if(game.developer.empty())game.developer=catalog.developer;if(game.genre.empty())game.genre=catalog.genre;
            if(game.image.empty()){game.image=catalog.image;game.artworkOrigin=catalog.artworkOrigin;}
        }
        game.path=std::move(absolutePath);
        game.systemId=system.name;game.systemTitle=system.fullName;
        game.logicalRoot=system.path; // configured root identity, not expanded scan mount
        game.relativePath=path.lexically_relative(romPath).generic_string();
        if(game.name.empty())game.name=path.stem().string();

        games.push_back(std::move(game));
        return false;
    });

    std::sort(games.begin(), games.end(),
        [](const Game& a, const Game& b) {
            // Preserve the existing byte-wise, case-insensitive ordering without
            // allocating two lowercase title strings for every comparison.
            return std::lexicographical_compare(a.name.begin(),a.name.end(),b.name.begin(),b.name.end(),
                [](unsigned char left,unsigned char right){return std::tolower(left)<std::tolower(right);});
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
