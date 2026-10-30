#include "EpgBackend.h"
#include "EpgSources.h"
#include <sstream>
#include <iostream>
#include <algorithm>
#include <cctype>
#include <ctime>
#include <fstream>
#include <stdexcept>
#include <unordered_set>
#include <pugixml.hpp>
#include <fcntl.h>
#include <unistd.h>
namespace media {namespace {
std::string normalize(const std::string& value,bool compact=false){std::string result;bool space=false;for(unsigned char c:value){if(c<128 && std::isspace(c)){space=!result.empty();continue;}if(compact && c<128 && !std::isalnum(c) && c!='+')continue;if(space && !compact)result+=' ';space=false;result+=char(c>='A'&&c<='Z'?c+32:c);}return result;}
void index(std::unordered_map<std::string,std::string>& map,const std::string& name,const std::string& id){if(name.empty())return;auto at=map.emplace(name,id);if(!at.second && at.first->second!=id)at.first->second.clear();}
}
std::string ChannelNameNormalizer::normalize(const std::string& value,const std::string& country){
 std::string text=media::normalize(value),out;
 // Strip country metadata only with an explicit delimiter, never arbitrary initials.
 const auto* c=epgCountry(country);if(c){
  for(const auto& prefix:{country,media::normalize(c->name),"["+country+"]"})if(text.compare(0,prefix.size(),prefix)==0){
   auto n=prefix.size();while(n<text.size() && text[n]==' ')++n;
   if(prefix.front()=='[' || (n<text.size() && (text[n]==':' || text[n]=='|' || text[n]=='-'))){text.erase(0,n+(prefix.front()=='['?0:1));break;}
  }
  const auto suffix=" ("+country+")";if(text.size()>suffix.size() && text.compare(text.size()-suffix.size(),suffix.size(),suffix)==0)text.resize(text.size()-suffix.size());
 }
 // Small Latin folding table; preserve unknown UTF-8 rather than guessing.
 static const std::pair<const char*,const char*> folds[]={{"à","a"},{"á","a"},{"ä","a"},{"â","a"},{"À","a"},{"Á","a"},{"Ä","a"},{"Â","a"},{"è","e"},{"é","e"},{"ê","e"},{"ë","e"},{"É","e"},{"È","e"},{"ì","i"},{"í","i"},{"ï","i"},{"ò","o"},{"ó","o"},{"ö","o"},{"ô","o"},{"Ö","o"},{"ù","u"},{"ú","u"},{"ü","u"},{"Ü","u"},{"ç","c"},{"Ç","c"},{"ñ","n"},{"Ñ","n"}};
 for(const auto& f:folds){std::size_t at=0;while((at=text.find(f.first,at))!=std::string::npos){text.replace(at,std::char_traits<char>::length(f.first),f.second);++at;}}
 std::vector<std::string> tokens;std::string token;bool digit=false;
 auto flush=[&]{if(!token.empty()){tokens.push_back(token);token.clear();}};
 for(unsigned char ch:text){if(ch<128 && !std::isalnum(ch) && ch!='+'){flush();continue;}bool d=ch>='0'&&ch<='9';if(!token.empty() && d!=digit)flush();token+=char(ch);digit=d;}flush();
 // Rejoin technical letter/number qualifiers split above before trimming suffixes.
 static const std::unordered_set<std::string> quality{"hd","sd","fhd","uhd","4k","1080","1080p","720","720p","hevc","h265","h264"};
 while(!tokens.empty()){
  if(tokens.size()>1 && quality.count(tokens[tokens.size()-2]+tokens.back())){tokens.pop_back();tokens.pop_back();continue;}
  if((tokens.back()=="1080" || tokens.back()=="720") && std::none_of(tokens.begin(),tokens.end()-1,[](const std::string& t){return !t.empty() && std::all_of(t.begin(),t.end(),[](char c){return c>='0' && c<='9';});}))break;
  if(quality.count(tokens.back())){tokens.pop_back();continue;}break;
 }
 for(const auto& t:tokens){if(!out.empty())out+=' ';out+=t;}return out;
}
namespace {
std::vector<std::string> words(const std::string& name){std::istringstream input(name);std::vector<std::string> out;std::string word;while(input>>word)out.push_back(word);return out;}
std::string numbers(const std::string& name){std::string out;for(const auto& word:words(name))if(std::all_of(word.begin(),word.end(),[](char c){return c>='0' && c<='9';}))out+=word+" ";return out;}
float similarity(const std::string& a,const std::string& b){
 if(a.size()<6 || b.size()<6 || a.size()>160 || b.size()>160 || numbers(a)!=numbers(b) || (a.find('+')!=std::string::npos)!=(b.find('+')!=std::string::npos))return 0;
 std::vector<unsigned> row(b.size()+1);for(unsigned j=0;j<row.size();++j)row[j]=j;
 for(unsigned i=1;i<=a.size();++i){unsigned prev=row[0];row[0]=i;for(unsigned j=1;j<=b.size();++j){unsigned old=row[j];row[j]=std::min({row[j]+1,row[j-1]+1,prev+(a[i-1]!=b[j-1])});prev=old;}}
 return 1.f-float(row.back())/std::max(a.size(),b.size());
}
std::string alias(const std::string& name,const std::string& country){
 if(country=="it"){if(name=="rai uno")return "rai 1";if(name=="rai due")return "rai 2";if(name=="rai tre")return "rai 3";}return name;
}
}
EpgMatcher::EpgMatcher(const std::vector<EpgChannel>& channels,const std::string& country):country_(country){
 std::unordered_set<std::string> duplicate;
 for(const auto& c:channels)if(!ids_.emplace(c.id,c.id).second)duplicate.insert(c.id);
 for(const auto& id:duplicate)ids_[id].clear();
 for(const auto& c:channels)if(!c.id.empty() && !duplicate.count(c.id))for(const auto& n:c.names){
  index(names_,normalize(n),c.id);const auto canonical=ChannelNameNormalizer::normalize(n,country_);
  index(compact_,canonical,c.id);index(aliases_,alias(canonical,country_),c.id);
  if(canonical.size()<=160 && candidates_.size()<100000){const auto i=candidates_.size();candidates_.push_back({canonical,c.id});for(const auto& token:words(canonical))if(token.size()>=3){auto& bucket=tokens_[token];if(bucket.size()<257)bucket.push_back(i);}}

 }
}
ChannelMatch EpgMatcher::resolve(const MediaEntry& entry,const std::string& manualId)const{
 if(!manualId.empty()){const auto at=ids_.find(manualId);return at==ids_.end()?ChannelMatch{}:ChannelMatch{at->second,1.f,MatchType::TvgId,at->second.empty()};}
 if(!entry.tvgId.empty()){auto it=ids_.find(entry.tvgId);if(it!=ids_.end())return {it->second,it->second.empty()?0.f:1.f,MatchType::TvgId,it->second.empty()};}
 for(const auto* name:{&entry.tvgName,&entry.name}){
  const auto exact=names_.find(normalize(*name));if(exact!=names_.end())return {exact->second,1.f,MatchType::Exact,exact->second.empty()};
  const auto key=ChannelNameNormalizer::normalize(*name,country_);if(key.empty())continue;
  auto at=compact_.find(key);if(at!=compact_.end())return {at->second,.98f,MatchType::Normalized,at->second.empty()};
  at=aliases_.find(alias(key,country_));if(at!=aliases_.end())return {at->second,.95f,MatchType::Alias,at->second.empty()};
 }
 // Bound fuzzy work by exact shared tokens. Common buckets fail closed.
 for(const auto* name:{&entry.tvgName,&entry.name}){
  const auto key=ChannelNameNormalizer::normalize(*name,country_);std::unordered_set<std::size_t> candidates;
  for(const auto& token:words(key)){auto at=tokens_.find(token);if(at!=tokens_.end() && at->second.size()<=256)for(auto i:at->second)candidates.insert(i);if(candidates.size()>256)break;}
  if(candidates.size()>256)continue;
  std::unordered_map<std::string,float> scores;for(auto i:candidates){const auto& c=candidates_[i];scores[c.id]=std::max(scores[c.id],similarity(key,c.name));}
  float best=0,second=0;std::string id;for(const auto& pair:scores)if(pair.second>best){second=best;best=pair.second;id=pair.first;}else second=std::max(second,pair.second);
  if(best>=.90f){if(best-second<.06f)return {{},best,MatchType::Fuzzy,true};return {id,best,MatchType::Fuzzy,false};}
 }
 return {};
}
std::string EpgMatcher::match(const MediaEntry& entry)const{return resolve(entry).id;}
std::optional<std::int64_t> xmltvTime(const std::string& value){
 // XMLTV permits partial timestamps; programme boundaries need at least minutes.
 auto split=value.find_first_of(" \t");const auto digits=value.substr(0,split);if(digits.size()!=12 && digits.size()!=14)return {};
 if(!std::all_of(digits.begin(),digits.end(),[](unsigned char c){return c>='0'&&c<='9';}))return {};
 auto num=[&](int n,int len){return std::stoi(digits.substr(n,len));};
 std::tm t{};t.tm_year=num(0,4)-1900;t.tm_mon=num(4,2)-1;t.tm_mday=num(6,2);t.tm_hour=num(8,2);t.tm_min=num(10,2);t.tm_sec=digits.size()==14?num(12,2):0;
 if(t.tm_year<70 || t.tm_year>300 || t.tm_mon<0 || t.tm_mon>11 || t.tm_mday<1 || t.tm_mday>31 || t.tm_hour>23 || t.tm_min>59 || t.tm_sec>59)return {};
 int offset=0;if(split!=std::string::npos){auto zone=value.substr(value.find_first_not_of(" \t",split)==std::string::npos?value.size():value.find_first_not_of(" \t",split));while(!zone.empty() && (zone.back()==' '||zone.back()=='\t'))zone.pop_back();
  if(!zone.empty() && zone!="UTC" && zone!="GMT" && zone!="Z"){if(zone.size()!=5 || (zone[0]!='+'&&zone[0]!='-') || !std::all_of(zone.begin()+1,zone.end(),[](unsigned char c){return c>='0'&&c<='9';}))return {};int hours=std::stoi(zone.substr(1,2)),minutes=std::stoi(zone.substr(3,2));if(hours>23 || minutes>59)return {};offset=(hours*60+minutes)*60*(zone[0]=='-'?-1:1);}}
 const auto before=t;const auto utc=timegm(&t);if(t.tm_year!=before.tm_year || t.tm_mon!=before.tm_mon || t.tm_mday!=before.tm_mday)return {};
 return std::int64_t(utc)-offset;
}
void bindEpg(EpgData& data,const Playlist& playlist){
 EpgMatcher matcher(data.channels,playlist.epgCountry);data.bindings.clear();std::size_t bytes=0;
 for(const auto& entry:playlist.entries){const auto id=matcher.match(entry);if(id.empty() || !data.programmes.count(id))continue;
  auto key=epgEntryKey(entry);const auto inserted=data.bindings.emplace(key,id);if(inserted.second)bytes+=key.size()+id.size();
  if(bytes>16*1024*1024)throw std::runtime_error("EPG bindings too large");
 }data.bindingsPrepared=true;
}
EpgData loadEpgWithFallback(const std::vector<std::string>& sources,const std::function<EpgData(const std::string&)>& load){
 for(const auto& source:sources){try{return load(source);}catch(const std::exception&){std::cerr<<"IPTV EPG: provider rejected; trying next source\n";}}
 throw std::runtime_error("EPG unavailable; cached guide retained");
}
void writeEpg(const std::filesystem::path& path,const EpgData& data){
 pugi::xml_document doc;auto root=doc.append_child("epg");root.append_attribute("version")=2;root.append_attribute("updated")=static_cast<long long>(data.updated);
 root.append_attribute("sourceChannels")=static_cast<unsigned>(data.statistics.channels);root.append_attribute("playlistChannels")=static_cast<unsigned>(data.statistics.playlist);root.append_attribute("matched")=static_cast<unsigned>(data.statistics.matched);
 for(const auto& c:data.channels){auto row=root.append_child("channel");row.append_attribute("id")=c.id.c_str();for(const auto& name:c.names)row.append_child("name").text()=name.c_str();auto it=data.programmes.find(c.id);if(it!=data.programmes.end())for(const auto& p:it->second){auto item=row.append_child("programme");item.append_attribute("start")=static_cast<long long>(p.start);item.append_attribute("end")=static_cast<long long>(p.end);item.append_child("title").text()=p.title.c_str();item.append_child("description").text()=p.description.c_str();item.append_child("category").text()=p.category.c_str();}}
 for(const auto& pair:data.bindings){auto row=root.append_child("binding");row.append_attribute("key")=pair.first.c_str();row.append_attribute("channel")=pair.second.c_str();}
 auto temporary=path.string()+".new-"+std::to_string(getpid());int fd=open(temporary.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(fd<0)throw std::runtime_error("Cannot save EPG cache");
 struct Writer:pugi::xml_writer {int fd;std::size_t bytes=0;bool ok=true;explicit Writer(int f):fd(f){}void write(const void* buffer,std::size_t size)override{if(bytes+size>32*1024*1024){ok=false;return;}bytes+=size;const char* p=static_cast<const char*>(buffer);while(size && ok){auto n=::write(fd,p,size);if(n<0 && errno==EINTR)continue;if(n<=0){ok=false;return;}p+=n;size-=n;}}} writer(fd);
 doc.save(writer,"",pugi::format_raw);bool ok=writer.ok && fsync(fd)==0;close(fd);if(!ok || rename(temporary.c_str(),path.c_str())){unlink(temporary.c_str());throw std::runtime_error("Cannot save EPG cache");}
}
}
