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
struct EpgData {std::int64_t updated=0;std::vector<EpgChannel> channels;std::unordered_map<std::string,std::vector<Programme>> programmes;};
struct NowNext {const Programme* current=nullptr;const Programme* next=nullptr;double progress=0;};
// ASCII case/spacing normalization preserves digits, quality tags and UTF-8.
// Fallback removes punctuation/spacing only; ambiguous results never match.
class EpgMatcher {
public:
 explicit EpgMatcher(const std::vector<EpgChannel>& channels);
 std::string match(const MediaEntry& entry)const;
private:
 std::unordered_map<std::string,std::string> ids_,names_,compact_;
};
std::optional<std::int64_t> xmltvTime(const std::string& value);
NowNext nowNext(const std::vector<Programme>& programmes,std::int64_t now);
std::string programmeTime(const Programme& programme);
EpgData parseXmltv(const std::filesystem::path& source,const Playlist& playlist,std::int64_t now);
void writeEpg(const std::filesystem::path& path,const EpgData& data);
EpgData readEpg(const std::filesystem::path& path);
}
