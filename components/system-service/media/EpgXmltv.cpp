#include "EpgBackend.h"
#include "../SafeText.h"
#include <expat.h>
#include <zlib.h>
#include <algorithm>
#include <array>
#include <cstring>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <unordered_set>
namespace media {namespace {
struct Reader {
 XML_Parser parser=nullptr;EpgData* data=nullptr;const std::unordered_set<std::string>* keep=nullptr;
 std::int64_t now=0;int depth=0,record=0;bool root=false,failed=false,channel=false,programme=false,retain=false;
 std::unordered_set<std::string> programmeIds;
 EpgChannel item;Programme show;std::string id,field,text;std::size_t count=0,retainedBytes=0;
 static std::string attr(const char** a,const char* key){for(;a && *a;a+=2)if(!std::strcmp(*a,key))return a[1];return {};}
 void fail(){failed=true;XML_StopParser(parser,XML_FALSE);}
 static void start(void* raw,const char* name,const char** attributes){auto& r=*static_cast<Reader*>(raw);try{r.begin(name,attributes);}catch(...){r.fail();}}
 void begin(const char* name,const char** a){
  if(++depth>64){fail();return;}if(depth==1){if(std::strcmp(name,"tv")){fail();return;}root=true;}
  if(depth==2 && !std::strcmp(name,"channel") && !keep){channel=true;record=depth;item={attr(a,"id"),{}};if(item.id.size()>1024){fail();return;}}
  if(depth==2 && !std::strcmp(name,"programme") && !keep){const auto channelId=attr(a,"channel");if(channelId.size()>1024){fail();return;}if(!channelId.empty() && programmeIds.insert(channelId).second){retainedBytes+=channelId.size();if(programmeIds.size()>100000 || retainedBytes>8*1024*1024){fail();return;}}}
  if(depth==2 && !std::strcmp(name,"programme") && keep){programme=true;record=depth;id=attr(a,"channel");retain=keep->count(id);show={};if(retain){const auto start=xmltvTime(attr(a,"start")),end=xmltvTime(attr(a,"stop"));if(!start || !end || *end<=*start || *end-*start>7*86400 || *end<=now || *start>now+epgRetentionSeconds)retain=false;else{show.start=*start;show.end=*end;}}}
  if((channel || (programme && retain)) && depth==record+1){field=(!std::strcmp(name,"display-name") || !std::strcmp(name,"title") || !std::strcmp(name,"desc") || !std::strcmp(name,"category"))?name:"";text.clear();}
 }
 static void characters(void* raw,const char* chars,int size){auto& r=*static_cast<Reader*>(raw);try{if(r.field.empty())return;const std::size_t maximum=r.field=="desc"?4096:1024;r.text.append(chars,std::min<std::size_t>(size,maximum-r.text.size()));}catch(...){r.fail();}}
 static void end(void* raw,const char* name){auto& r=*static_cast<Reader*>(raw);try{r.finish(name);}catch(...){r.fail();}}
 void finish(const char* name){
  if((channel || programme) && depth==record+1){while(!text.empty() && !service_text::validUtf8(text))text.pop_back();if(channel && field=="display-name" && !text.empty()){if(item.names.size()<8)item.names.push_back(text);}if(programme && retain){if(field=="title" && show.title.empty())show.title=text;else if(field=="desc" && show.description.empty())show.description=text;else if(field=="category" && show.category.empty())show.category=text;}field.clear();text.clear();}
  if(depth==record && channel && !std::strcmp(name,"channel")){if(!item.id.empty()){retainedBytes+=item.id.size();for(const auto& n:item.names)retainedBytes+=n.size();if(retainedBytes>8*1024*1024){fail();return;}if(data->channels.size()>=100000){fail();return;}data->channels.push_back(std::move(item));}channel=false;}
  if(depth==record && programme && !std::strcmp(name,"programme")){if(retain && !show.title.empty()){if(++count>100000){fail();return;}retainedBytes+=show.title.size()+show.description.size()+show.category.size()+id.size();if(retainedBytes>24*1024*1024){fail();return;}data->programmes[id].push_back(std::move(show));}programme=false;retain=false;}
  --depth;
 }
 static void entity(void* raw,const char*,int,const char*,int,const char*,const char*,const char*,const char*){static_cast<Reader*>(raw)->fail();}
 static int external(XML_Parser,const char*,const char*,const char*,const char*){return XML_STATUS_ERROR;}
 void parse(const std::filesystem::path& path){
  parser=XML_ParserCreate(nullptr);if(!parser)throw std::runtime_error("EPG parser unavailable");struct Xml{XML_Parser value;~Xml(){XML_ParserFree(value);}} xml{parser};
  XML_SetUserData(parser,this);XML_SetElementHandler(parser,start,end);XML_SetCharacterDataHandler(parser,characters);XML_SetEntityDeclHandler(parser,entity);XML_SetExternalEntityRefHandler(parser,external);XML_SetParamEntityParsing(parser,XML_PARAM_ENTITY_PARSING_NEVER);
  gzFile input=gzopen(path.c_str(),"rb");if(!input)throw std::runtime_error("Cannot open EPG source");struct Gzip{gzFile value;~Gzip(){if(value)gzclose(value);}} gzip{input};
  std::array<char,65536> buffer{};std::uint64_t bytes=0;
  for(;;){const int n=gzread(input,buffer.data(),buffer.size());if(n<0)throw std::runtime_error("Invalid compressed EPG");if((bytes+=n)>512ULL*1024*1024)throw std::runtime_error("EPG exceeds the processing limit");if(XML_Parse(parser,buffer.data(),n,n==0)==XML_STATUS_ERROR || failed)throw std::runtime_error("Invalid XMLTV data or EPG limits exceeded");if(!n)break;}
  if(!root || depth!=0)throw std::runtime_error("Invalid XMLTV data");if(gzclose(input)!=Z_OK){gzip.value=nullptr;throw std::runtime_error("Invalid compressed EPG");}gzip.value=nullptr;
 }
};
}
EpgData parseXmltv(const std::filesystem::path& source,const Playlist& playlist,std::int64_t now){
 EpgData channels;Reader first;first.data=&channels;first.parse(source);if(channels.channels.empty() || first.programmeIds.empty())throw std::runtime_error("EPG has no channels or programmes");std::unordered_set<std::string> declared;for(const auto& c:channels.channels)declared.insert(c.id);for(const auto& id:first.programmeIds)if(!declared.count(id))channels.channels.push_back({id,{}});EpgMatcher matcher(channels.channels,playlist.epgCountry);
 std::unordered_set<std::string> keep;std::unordered_map<std::string,std::string> bindings;std::size_t matched=0,bindingBytes=0,ambiguous=0;const bool debug=std::getenv("RETRORUN_EPG_MATCH_DEBUG")!=nullptr;
 for(const auto& entry:playlist.entries){auto match=matcher.resolve(entry);auto id=match.id;if(match.ambiguous)++ambiguous;if(debug)std::cerr<<"IPTV EPG match: method="<<static_cast<int>(match.type)<<" confidence="<<match.confidence<<" ambiguous="<<match.ambiguous<<"\n";if(!id.empty()){keep.insert(id);++matched;auto key=epgEntryKey(entry);if(bindings.emplace(key,id).second)bindingBytes+=key.size()+id.size();if(bindingBytes>16*1024*1024)throw std::runtime_error("EPG bindings too large");}}
 EpgData result;result.updated=now;result.statistics={channels.channels.size(),playlist.entries.size(),matched,ambiguous};std::unordered_set<std::string> added;for(auto& c:channels.channels)if(keep.count(c.id) && added.insert(c.id).second){if(result.channels.size()>=20000)throw std::runtime_error("Too many EPG channels");result.channels.push_back(std::move(c));}
 Reader programmes;programmes.data=&result;programmes.keep=&keep;programmes.now=now;programmes.parse(source);
 std::size_t retained=0;for(auto& pair:result.programmes){auto& list=pair.second;std::sort(list.begin(),list.end(),[](const Programme& a,const Programme& b){return a.start<b.start || (a.start==b.start && (a.end<b.end || (a.end==b.end && a.title<b.title)));});list.erase(std::unique(list.begin(),list.end(),[](const Programme& a,const Programme& b){return a.start==b.start && a.end==b.end && a.title==b.title;}),list.end());retained+=list.size();}
 for(const auto& [id,items]:result.programmes)for(const auto& programme:items)result.coverageEnd=std::max(result.coverageEnd,programme.end);
 if(result.channels.empty() || !retained)throw std::runtime_error("No matching EPG programmes found");
 std::cerr<<"IPTV EPG: playlist "<<playlist.entries.size()<<", matched "<<matched<<", retained "<<retained<<" programmes\n";
 result.bindings=std::move(bindings);result.bindingsPrepared=true;return result;
}
}
