#include "GameLibrary.h"
#include <iomanip>
#include <iostream>
#include <sstream>
#include <algorithm>

namespace fs = std::filesystem;

namespace {
std::string fileTicks(fs::file_time_type time)
{
    // libc++ uses a 128-bit file clock on macOS; preserve all bits without
    // relying on ostream support or narrowing timestamps to 64 bits.
    auto ticks = time.time_since_epoch().count();
    const bool negative = ticks < 0;
    std::string result;
    do {
        const int digit = static_cast<int>(ticks % 10);
        result += static_cast<char>('0' + (digit < 0 ? -digit : digit));
        ticks /= 10;
    } while (ticks);
    if (negative) result += '-';
    std::reverse(result.begin(), result.end());
    return result;
}
}

GameLibrary::GameLibrary(std::size_t byteBudget, std::size_t systemLimit)
    : byteBudget_(byteBudget), systemLimit_(systemLimit) {}

bool GameLibrary::Stamp::operator==(const Stamp& other) const
{
    return valid && other.valid && metadataExists == other.metadataExists &&
        directoryTime == other.directoryTime && metadataTime == other.metadataTime &&
        metadataSize == other.metadataSize && directories == other.directories;
}

GameLibrary::Stamp GameLibrary::stamp(const System& system, const fs::path& directory)
{
    Stamp result;
    std::error_code error;
    result.directoryTime = fs::last_write_time(directory, error);
    if (error) return result;
    const auto metadata = directory / "gamelist.xml";
    result.metadataExists = fs::exists(metadata, error);
    if (error) return result;
    if (result.metadataExists) {
        result.metadataTime = fs::last_write_time(metadata, error);
        if (error) return result;
        result.metadataSize = fs::file_size(metadata, error);
        if (error) return result;
    }
    try { result.directories=RomScanner::directoryRevision(system,directory); }
    catch (const fs::filesystem_error&) { return result; }
    result.valid = true;
    return result;
}

std::size_t GameLibrary::estimatedBytes(const std::vector<Game>& games)
{
    // Conservative approximation: includes inline string capacities as well.
    std::size_t bytes = sizeof(games) + games.capacity() * sizeof(Game);
    for (const auto& game : games) {
        for (const auto* field : {&game.name, &game.path, &game.description,
                &game.image, &game.marquee, &game.video, &game.developer,
                &game.publisher, &game.genre, &game.players, &game.releaseDate, &game.systemId, &game.systemTitle, &game.logicalRoot, &game.relativePath})
            bytes += field->capacity() + 1;
    }
    return bytes;
}

GameLibrary::Games GameLibrary::games(const System& system, const fs::path& configDirectory)
{
    const auto directory = RomScanner::resolveRomPath(system, configDirectory);
    auto before = stamp(system, directory);
    for (auto it = entries_.begin(); it != entries_.end(); ++it) {
        if (it->system != system.name || it->directory != directory ||
            it->extensions != system.extensions) continue;
        if (it->stamp == before) {
            entries_.splice(entries_.begin(), entries_, it);
            lastLoadSource_ = "memory cache";
            return entries_.front().games;
        }
        bytes_ -= it->bytes;
        entries_.erase(it);
        break;
    }

    std::ostringstream identity;
    identity << std::quoted(system.name) << ' ' << std::quoted(directory.string());
    for (const auto& extension : system.extensions) identity << ' ' << std::quoted(extension);
    auto revision = [](const Stamp& value) {
        std::ostringstream out;
        out << fs::file_time_type::period::num << '/' << fs::file_time_type::period::den << ' '
            << fileTicks(value.directoryTime) << ' ' << value.metadataExists
            << ' ' << fileTicks(value.metadataTime) << ' ' << value.metadataSize << ' ' << std::quoted(value.directories);
        return out.str();
    };
    auto cached = before.valid && persistentReads_ ? disk_.load(identity.str(), revision(before)) : std::nullopt;
    if (cached && !(before == stamp(system, directory))) {
        cached.reset(); before = stamp(system, directory);
    }
    lastLoadSource_ = cached ? "disk cache" : "scan";
    auto result = std::make_shared<const std::vector<Game>>(
        cached ? std::move(*cached) : RomScanner{}.scan(system, configDirectory));
    const bool stable = before == stamp(system, directory);
    if (!cached && stable) disk_.save(identity.str(), revision(before), *result);
    const auto bytes = estimatedBytes(*result);
    // Do not retain unstable snapshots or oversized lists after the view releases
    // them. The active view may still show a list larger than the cache budget.
    if (systemLimit_ && bytes <= byteBudget_ && stable) {
        while (!entries_.empty() &&
               (entries_.size() >= systemLimit_ || bytes > byteBudget_ - bytes_)) {
            bytes_ -= entries_.back().bytes;
            entries_.pop_back();
        }
        entries_.push_front({system.name, directory, system.extensions, before, result, bytes});
        bytes_ += bytes;
    }
    return result;
}

void GameLibrary::setCacheDirectory(const fs::path& directory)
{
    clear(false);
    disk_ = LibraryCache(directory);
    persistentReads_ = true;
}

void GameLibrary::clear(bool persistent)
{
    entries_.clear();
    bytes_ = 0;
    if (persistent && !disk_.clear()) {
        persistentReads_ = false;
        std::cerr << "Cannot invalidate library disk cache; bypassing it for this process" << std::endl;
    }
}

void GameLibrary::invalidateSystem(const std::string& system){
    for(auto it=entries_.begin();it!=entries_.end();)if(it->system==system){bytes_-=it->bytes;it=entries_.erase(it);}else ++it;
}
