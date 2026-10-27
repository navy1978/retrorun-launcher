#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include <cstdint>
#include <optional>

struct RecentGame {
    std::string system,path;
    std::uint64_t launched=0,count=0;
    std::optional<std::uint64_t> lastSessionSeconds;
    std::uint64_t totalSessionSeconds=0;
    std::string lastOutcome;
    bool sessionPending=false;
};
// Bounded references only: metadata/artwork continue to belong to GameLibrary.
class RecentGames {
public:
    static constexpr std::size_t limit=32;
    static std::vector<RecentGame> load(const std::filesystem::path& file);
    // Prepare atomically; supervisor commits this file only after successful exec.
    static std::filesystem::path stage(const std::filesystem::path& file,
        const std::string& system,const std::string& rom,std::uint64_t when);
    static std::size_t remove(const std::filesystem::path& file,const std::string& system={},const std::string& rom={},bool all=false);
    static bool complete(const std::filesystem::path& file,const std::string& system,
        const std::string& rom,std::uint64_t launched,std::uint64_t seconds,const std::string& outcome);
};
