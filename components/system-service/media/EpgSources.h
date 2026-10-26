#pragma once
#include <array>
#include <string>
namespace media {
struct EpgSourcePreset {const char* id;const char* label;const char* url;};
// Verified public XMLTV endpoints. No guide content is bundled. Keep provider
// routing in the OS service; UI receives names/opaque IDs, never private URLs.
inline constexpr std::array<EpgSourcePreset,5> epgSourcePresets{{
 {"epgshare-be","EPGShare — Belgium","https://epgshare01.online/epgshare01/epg_ripper_BE2.xml.gz"},
 {"epgshare-fr","EPGShare — France","https://epgshare01.online/epgshare01/epg_ripper_FR1.xml.gz"},
 {"epgshare-de","EPGShare — Germany","https://epgshare01.online/epgshare01/epg_ripper_DE1.xml.gz"},
 {"epgshare-it","EPGShare — Italy","https://epgshare01.online/epgshare01/epg_ripper_IT1.xml.gz"},
 {"tvit-it","TvIt — Italy (free-to-air)","https://tvit.leicaflorianrobert.dev/epg/list.xml"}
}};
inline const EpgSourcePreset* epgSourcePreset(const std::string& id){for(const auto& p:epgSourcePresets)if(id==p.id)return &p;return nullptr;}
}
