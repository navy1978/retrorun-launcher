#pragma once
#include "M3UParser.h"
#include <cstdint>
#include <filesystem>
#include <optional>
#include <string>
#include <unordered_map>
#include <vector>
namespace media {
inline constexpr std::int64_t epgRetentionSeconds=48*3600;
struct EpgChannel {std::string id;std::vector<std::string> names;};
struct Programme {std::int64_t start=0,end=0;std::string title,description,category;};
struct EpgStatistics {std::size_t channels=0,playlist=0,matched=0,ambiguous=0;};
struct EpgData {EpgStatistics statistics;std::int64_t updated=0,coverageEnd=0;std::vector<EpgChannel> channels;std::unordered_map<std::string,std::vector<Programme>> programmes;std::unordered_map<std::string,std::string> bindings;bool bindingsPrepared=false;};
struct NowNext {const Programme* current=nullptr;const Programme* next=nullptr;double progress=0;};
// Stable transport identity, not fuzzy matching or provider policy.
std::string epgEntryKey(const MediaEntry& entry);
NowNext nowNext(const std::vector<Programme>& programmes,std::int64_t now);
std::string programmeTime(const Programme& programme);
// Cache refresh/retry policy and prepared channel lookup belong to the backend.
bool epgNeedsRefresh(std::int64_t updated,std::int64_t attempted,std::int64_t now,bool invalidated=false);
NowNext cachedNowNext(const EpgData& data,const MediaEntry& entry,std::int64_t now);
EpgData readEpg(const std::filesystem::path& path);
}
