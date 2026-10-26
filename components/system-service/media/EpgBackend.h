#pragma once
#include "Epg.h"
namespace media {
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
void bindEpg(EpgData& data,const Playlist& playlist);
EpgData parseXmltv(const std::filesystem::path& source,const Playlist& playlist,std::int64_t now);
void writeEpg(const std::filesystem::path& path,const EpgData& data);
}
