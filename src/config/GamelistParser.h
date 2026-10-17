#pragma once
#include "model/Game.h"
#include <filesystem>
#include <unordered_map>

class GamelistParser
{
public:
    using MetadataMap = std::unordered_map<std::string, Game>;

    MetadataMap parse(const std::filesystem::path& gamelistPath) const;

private:
    static std::string normalizeGamePath(
        const std::filesystem::path& gamePath,
        const std::filesystem::path& romDirectory
    );

    static bool parseBool(const char* value);
    static int parseInt(const char* value);
    static float parseFloat(const char* value);
};
