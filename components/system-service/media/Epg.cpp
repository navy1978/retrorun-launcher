#include "Epg.h"
#include <algorithm>
#include <unordered_set>
#include <ctime>
#include <stdexcept>
#include <pugixml.hpp>
namespace media {
std::string epgEntryKey(const MediaEntry& entry){
 std::string key;for(const auto* value:{&entry.tvgId,&entry.tvgName,&entry.name}){key+=std::to_string(value->size());key+=':';key+=*value;}return key;
}
NowNext nowNext(const std::vector<Programme>& programmes,std::int64_t now){NowNext result;for(const auto& p:programmes){if(p.start<=now && p.end>now){if(!result.current || p.start>result.current->start)result.current=&p;}if(p.start>now && (!result.next || p.start<result.next->start))result.next=&p;}if(result.current)result.progress=std::clamp(double(now-result.current->start)/double(result.current->end-result.current->start),0.0,1.0);return result;}
std::string programmeTime(const Programme& p){auto format=[](std::int64_t seconds){std::time_t value=seconds;std::tm t{};localtime_r(&value,&t);char text[24]{};std::strftime(text,sizeof(text),"%H:%M",&t);return std::string(text);};return format(p.start)+" - "+format(p.end);}
EpgData readEpg(const std::filesystem::path& path){
 std::error_code error;const auto bytes=std::filesystem::file_size(path,error);if(error || bytes>32*1024*1024)throw std::runtime_error("EPG cache unavailable");
 pugi::xml_document doc;if(!doc.load_file(path.c_str(),pugi::parse_default))throw std::runtime_error("Invalid EPG cache");auto root=doc.child("epg");const auto version=root.attribute("version").as_int();if(version!=1 && version!=2)throw std::runtime_error("Invalid EPG cache");EpgData result;result.bindingsPrepared=version==2;result.updated=root.attribute("updated").as_llong();result.statistics={root.attribute("sourceChannels").as_uint(),root.attribute("playlistChannels").as_uint(),root.attribute("matched").as_uint(),0};std::size_t count=0;
 for(auto c:root.children("channel")){if(result.channels.size()>=20000)throw std::runtime_error("EPG cache too large");EpgChannel channel;channel.id=c.attribute("id").value();for(auto n:c.children("name"))channel.names.emplace_back(n.text().as_string());result.channels.push_back(std::move(channel));auto& items=result.programmes[result.channels.back().id];for(auto p:c.children("programme")){if(++count>100000)throw std::runtime_error("EPG cache too large");Programme item{p.attribute("start").as_llong(),p.attribute("end").as_llong(),p.child_value("title"),p.child_value("description"),p.child_value("category")};if(item.end>item.start && !item.title.empty())items.push_back(std::move(item));}}
 std::size_t bindingBytes=0;for(auto b:root.children("binding")){
  std::string key=b.attribute("key").value(),id=b.attribute("channel").value();bindingBytes+=key.size()+id.size();
  if(result.bindings.size()>=500000 || key.size()>4096 || bindingBytes>16*1024*1024)throw std::runtime_error("EPG bindings too large");
  if(result.programmes.count(id))result.bindings.emplace(std::move(key),std::move(id));
 }
 std::unordered_set<std::string> covered;for(const auto& [key,id]:result.bindings)covered.insert(id);
 for(const auto& id:covered){const auto at=result.programmes.find(id);if(at!=result.programmes.end())for(const auto& programme:at->second)result.coverageEnd=std::max(result.coverageEnd,programme.end);}
 return result;
}
}

namespace media {
bool epgNeedsRefresh(std::int64_t updated,std::int64_t attempted,std::int64_t now,bool invalidated){
 if(now<=0)return false;
 const bool stale=invalidated || updated<=0 || (updated>now?updated-now>600:now-updated>=86400);
 const bool retry=attempted<=0 || (attempted>now?attempted-now>600:now-attempted>=3600);
 return stale && retry;
}
NowNext cachedNowNext(const EpgData& data,const MediaEntry& entry,std::int64_t now){
 const auto binding=data.bindings.find(epgEntryKey(entry));if(binding==data.bindings.end())return {};
 const auto at=data.programmes.find(binding->second);
 return at==data.programmes.end()?NowNext{}:nowNext(at->second,now);
}
}
