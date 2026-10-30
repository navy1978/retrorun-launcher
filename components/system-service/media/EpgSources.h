#pragma once
#include <array>
#include <string>
#include <vector>
namespace media {
struct EpgCountry {const char* code;const char* name;};
inline constexpr std::array<EpgCountry,10> epgCountries{{{"be","Belgium"},{"it","Italy"},{"fr","France"},{"de","Germany"},{"es","Spain"},{"gb","United Kingdom"},{"nl","Netherlands"},{"ch","Switzerland"},{"at","Austria"},{"pt","Portugal"}}};
inline const EpgCountry* epgCountry(const std::string& code){for(const auto& c:epgCountries)if(code==c.code)return &c;return nullptr;}
struct EpgProvider {const char* id;const char* name;};
inline constexpr std::array<EpgProvider,3> epgProviders{{{"iptv-epg","IPTV-EPG.org"},{"epgshare","EPGShare01"},{"freeepg","FreeEPG"}}};
inline std::vector<std::string> epgProviderUrls(const std::string& country,const std::string& provider){
 if(!epgCountry(country))return {};
 std::vector<std::string> urls;
 if(provider=="auto" || provider=="iptv-epg")urls.push_back("https://iptv-epg.org/files/epg-"+country+".xml");
 if(provider=="auto" || provider=="epgshare")for(const auto& pair:std::array<std::pair<const char*,const char*>,4>{{{"be","BE2"},{"it","IT1"},{"fr","FR1"},{"de","DE1"}}})if(country==pair.first)urls.push_back(std::string("https://epgshare01.online/epgshare01/epg_ripper_")+pair.second+".xml.gz");
 if(provider=="auto" || provider=="freeepg")urls.push_back("https://free-epg.de/api/epg/"+country+".xml.gz");
 return urls;
}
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
