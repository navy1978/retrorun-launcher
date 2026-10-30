#pragma once
#include "Epg.h"
#include <functional>
namespace media {
enum class MatchType { None, TvgId, Exact, Normalized, Alias, Fuzzy };
struct ChannelMatch {std::string id;float confidence=0;MatchType type=MatchType::None;bool ambiguous=false;};
class ChannelNameNormalizer {public: static std::string normalize(const std::string& name,const std::string& country="");};
class EpgMatcher {
public:
 explicit EpgMatcher(const std::vector<EpgChannel>& channels,const std::string& country="");
 ChannelMatch resolve(const MediaEntry& entry,const std::string& manualId="")const;
 std::string match(const MediaEntry& entry)const;
private:
 std::unordered_map<std::string,std::string> ids_,names_,compact_,aliases_;
 struct Candidate {std::string name,id;};
 std::vector<Candidate> candidates_;
 std::unordered_map<std::string,std::vector<std::size_t>> tokens_;
 std::string country_;
};
std::optional<std::int64_t> xmltvTime(const std::string& value);
void bindEpg(EpgData& data,const Playlist& playlist);
EpgData parseXmltv(const std::filesystem::path& source,const Playlist& playlist,std::int64_t now);
EpgData loadEpgWithFallback(const std::vector<std::string>& sources,const std::function<EpgData(const std::string&)>& load);
void writeEpg(const std::filesystem::path& path,const EpgData& data);
}
