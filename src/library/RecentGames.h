#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include <cstdint>

struct RecentGame {
    std::string system,path;
    std::uint64_t launched=0,count=0;
};
// Bounded references only: metadata/artwork continue to belong to GameLibrary.
class RecentGames {
public:
    static constexpr std::size_t limit=32;
    static std::vector<RecentGame> load(const std::filesystem::path& file);
    // Prepare atomically; supervisor commits this file only after successful exec.
    static std::filesystem::path stage(const std::filesystem::path& file,
        const std::string& system,const std::string& rom,std::uint64_t when);
};
