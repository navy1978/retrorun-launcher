#pragma once
#include <filesystem>
#include <vector>
#include <ctime>
#include <cstdint>

struct ScreenshotEntry {
    std::filesystem::path path;
    std::time_t modified=0;
    std::uintmax_t bytes=0;
};
struct ScreenshotCatalog {
    static constexpr std::size_t capacity=512,scanLimit=16384;
    std::vector<ScreenshotEntry> entries;
    bool limited=false,unavailable=false;
    static ScreenshotCatalog scan(const std::vector<std::filesystem::path>& roots);
};
