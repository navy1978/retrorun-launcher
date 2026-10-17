#pragma once
#include "model/Game.h"
#include "model/System.h"
#include <filesystem>
#include <string>
#include <vector>

class RomScanner
{
public:
    std::vector<Game> scan(
        const System& system,
        const std::filesystem::path& configDirectory) const;

private:
    static std::filesystem::path resolveRomPath(
        const System& system,
        const std::filesystem::path& configDirectory);

    static bool extensionMatches(
        const std::filesystem::path& path,
        const std::vector<std::string>& extensions);

    static std::string lower(std::string value);
};
