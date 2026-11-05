#pragma once
#include <filesystem>
#include <cstdint>
#include <functional>
#include <string>
#include <vector>

struct DiscIdentity {
    std::string serial, region;
    std::uint64_t trackBytes=0;
    std::vector<std::filesystem::path> files;
};
// Format-aware serial from game data, never inferred from filenames. Bounded
// sector reads; codecs are linked only into the on-demand scraper helper.
DiscIdentity identifyDisc(const std::filesystem::path& path,const std::string& system,
                          const std::function<bool()>& cancelled = {});

struct DiscTrackIdentity {
    std::string sha1;
    std::uint64_t bytes=0;
    std::vector<std::filesystem::path> files;
};
// Exact raw first-data-track identity for Redump Neo Geo CD metadata.
DiscTrackIdentity identifyNeoCdTrack(const std::filesystem::path& path,
    const std::function<bool()>& cancelled = {});
