#pragma once
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

struct LibretroRecord {
    std::string name, sha1, developer, genre, region;
    unsigned year = 0;
    std::uint64_t size = 0;
    std::string serial;
    std::string romName; // Provider arcade set filename, independent of ZIP packaging.
};

// Bounded reader for the upstream RARCHDB header and MessagePack records.
std::vector<LibretroRecord> readLibretroDatabase(const std::filesystem::path& path);
