#pragma once
#include <filesystem>
#include <optional>
#include <string>
struct GameFileInfo {
    std::string filename,format;
    std::optional<std::uintmax_t> bytes,allocatedBytes;
};
// One filesystem query when opening game details, never from rendering.
GameFileInfo readGameFileInfo(const std::filesystem::path& file);
