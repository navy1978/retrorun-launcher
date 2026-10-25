#include "Epg.h"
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
EpgMatcher::EpgMatcher(const std::vector<EpgChannel>& channels){
 std::unordered_set<std::string> duplicate;
 for(const auto& c:channels)if(!ids_.emplace(c.id,c.id).second)duplicate.insert(c.id);
 for(const auto& id:duplicate)ids_[id].clear();
 for(const auto& c:channels)if(!c.id.empty() && !duplicate.count(c.id))for(const auto& n:c.names){index(names_,normalize(n),c.id);index(compact_,normalize(n,true),c.id);}
}
std::string EpgMatcher::match(const MediaEntry& entry)const{

 if(!entry.tvgId.empty()){auto it=ids_.find(entry.tvgId);if(it!=ids_.end())return it->second;}
 for(const auto* name:{&entry.tvgName,&entry.name}){auto key=normalize(*name);auto it=names_.find(key);if(it!=names_.end())return it->second;}
 for(const auto* name:{&entry.tvgName,&entry.name}){auto key=normalize(*name,true);if(key.size()<4)continue;auto it=compact_.find(key);if(it!=compact_.end())return it->second;}
 return {};
}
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
NowNext nowNext(const std::vector<Programme>& programmes,std::int64_t now){NowNext result;for(const auto& p:programmes){if(p.start<=now && p.end>now){if(!result.current || p.start>result.current->start)result.current=&p;}if(p.start>now && (!result.next || p.start<result.next->start))result.next=&p;}if(result.current)result.progress=std::clamp(double(now-result.current->start)/double(result.current->end-result.current->start),0.0,1.0);return result;}
std::string programmeTime(const Programme& p){auto format=[](std::int64_t seconds){std::time_t value=seconds;std::tm t{};localtime_r(&value,&t);char text[24]{};std::strftime(text,sizeof(text),"%H:%M",&t);return std::string(text);};return format(p.start)+" - "+format(p.end);}
void writeEpg(const std::filesystem::path& path,const EpgData& data){
 pugi::xml_document doc;auto root=doc.append_child("epg");root.append_attribute("version")=1;root.append_attribute("updated")=static_cast<long long>(data.updated);
 for(const auto& c:data.channels){auto row=root.append_child("channel");row.append_attribute("id")=c.id.c_str();for(const auto& name:c.names)row.append_child("name").text()=name.c_str();auto it=data.programmes.find(c.id);if(it!=data.programmes.end())for(const auto& p:it->second){auto item=row.append_child("programme");item.append_attribute("start")=static_cast<long long>(p.start);item.append_attribute("end")=static_cast<long long>(p.end);item.append_child("title").text()=p.title.c_str();item.append_child("description").text()=p.description.c_str();item.append_child("category").text()=p.category.c_str();}}
 auto temporary=path.string()+".new-"+std::to_string(getpid());int fd=open(temporary.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(fd<0)throw std::runtime_error("Cannot save EPG cache");
 struct Writer:pugi::xml_writer {int fd;std::size_t bytes=0;bool ok=true;explicit Writer(int f):fd(f){}void write(const void* buffer,std::size_t size)override{if(bytes+size>32*1024*1024){ok=false;return;}bytes+=size;const char* p=static_cast<const char*>(buffer);while(size && ok){auto n=::write(fd,p,size);if(n<0 && errno==EINTR)continue;if(n<=0){ok=false;return;}p+=n;size-=n;}}} writer(fd);
 doc.save(writer,"",pugi::format_raw);bool ok=writer.ok && fsync(fd)==0;close(fd);if(!ok || rename(temporary.c_str(),path.c_str())){unlink(temporary.c_str());throw std::runtime_error("Cannot save EPG cache");}
}
EpgData readEpg(const std::filesystem::path& path){
 std::error_code error;const auto bytes=std::filesystem::file_size(path,error);if(error || bytes>32*1024*1024)throw std::runtime_error("EPG cache unavailable");
 pugi::xml_document doc;if(!doc.load_file(path.c_str(),pugi::parse_default))throw std::runtime_error("Invalid EPG cache");auto root=doc.child("epg");if(root.attribute("version").as_int()!=1)throw std::runtime_error("Invalid EPG cache");EpgData result;result.updated=root.attribute("updated").as_llong();std::size_t count=0;
 for(auto c:root.children("channel")){if(result.channels.size()>=20000)throw std::runtime_error("EPG cache too large");EpgChannel channel;channel.id=c.attribute("id").value();for(auto n:c.children("name"))channel.names.emplace_back(n.text().as_string());result.channels.push_back(std::move(channel));auto& items=result.programmes[result.channels.back().id];for(auto p:c.children("programme")){if(++count>100000)throw std::runtime_error("EPG cache too large");Programme item{p.attribute("start").as_llong(),p.attribute("end").as_llong(),p.child_value("title"),p.child_value("description"),p.child_value("category")};if(item.end>item.start && !item.title.empty())items.push_back(std::move(item));}}
 return result;
}
}
