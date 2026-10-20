#pragma once
#include "model/Game.h"
#include "model/System.h"
#include <filesystem>
#include <cstddef>
#include <string>
#include <vector>

class RomScanner
{
public:
    static std::size_t countGames(const System& system, const std::filesystem::path& configDirectory);
    static bool hasGames(const System& system, const std::filesystem::path& configDirectory);
    std::vector<Game> scan(
        const System& system,
        const std::filesystem::path& configDirectory, bool loadMetadata = true) const;

    // Shared by library identity/invalidation; keeps path rules in one place.
    static std::filesystem::path resolveRomPath(
        const System& system,
        const std::filesystem::path& configDirectory);

    static std::string directoryRevision(const System& system, const std::filesystem::path& root);

private:
    static bool extensionMatches(
        const std::filesystem::path& path,
        const std::vector<std::string>& extensions);

    static std::string lower(std::string value);
};
