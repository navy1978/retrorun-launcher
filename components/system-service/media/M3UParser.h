#pragma once
#include <cstddef>
#include <istream>
#include <string>
#include <string_view>
#include <vector>
namespace media {
enum class MediaType { Live,VOD,Unknown };
struct MediaEntry {std::string name,url;std::size_t group=0;MediaType type=MediaType::Unknown;std::string tvgId,tvgName,tvgLogo;};
struct MediaGroup {std::string name;std::vector<std::size_t> entries;};
struct Playlist {
 std::string epgCountry;
 std::vector<std::string> epgUrls;
 std::vector<MediaEntry> entries;
 std::vector<MediaGroup> groups;
 std::size_t warnings=0;
 bool hlsManifest=false;
};
// Pure model/parser only. No logging, network, persistence or player process.
// Group strings are interned; group views contain indices, not copied entries.
Playlist parseM3U(std::string_view text);
// File-backed large imports retain parsed fields only, never the source text.
Playlist parseM3UStream(std::istream& input,std::size_t maximumEntries=500000);
}
