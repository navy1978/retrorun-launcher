#pragma once
#include "RomScanner.h"
#include "LibraryCache.h"
#include <list>
#include <memory>

// Immutable snapshots can be shared by views without copying game metadata.
// The cache is lazy, bounded and checked only when a system is opened.
class GameLibrary
{
public:
    using Games = std::shared_ptr<const std::vector<Game>>;
    explicit GameLibrary(std::size_t byteBudget = 8 * 1024 * 1024,
                         std::size_t systemLimit = 4);
    Games games(const System& system, const std::filesystem::path& configDirectory);
    void setCacheDirectory(const std::filesystem::path& directory);
    void clear(bool persistent = true);
    void invalidateSystem(const std::string& system);
    const char* lastLoadSource() const { return lastLoadSource_; }

private:
    struct Stamp {
        bool valid = false;
        bool metadataExists = false;
        std::string directories;
        std::filesystem::file_time_type directoryTime{}, metadataTime{};
        std::uintmax_t metadataSize = 0;
        bool operator==(const Stamp& other) const;
    };
    struct Entry {
        std::string system;
        std::filesystem::path directory;
        std::vector<std::string> extensions;
        Stamp stamp;
        Games games;
        std::size_t bytes;
    };
    static Stamp stamp(const System& system, const std::filesystem::path& directory);
    static std::size_t estimatedBytes(const std::vector<Game>& games);
    std::list<Entry> entries_; // Most recently used first; at most systemLimit_.
    std::size_t byteBudget_, systemLimit_, bytes_ = 0;
    LibraryCache disk_;
    bool persistentReads_ = true;
    const char* lastLoadSource_ = "scan";
};
