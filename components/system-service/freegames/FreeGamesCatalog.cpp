#include "FreeGames.h"
#include "StrictCatalogJson.h"
#include "library/DemoScenePaths.h"
#include "../ServiceJson.h"
#include "../testsuite/TestCatalog.h"
#include <fstream>
#include <algorithm>
#include <cctype>
#include <set>
#include <fcntl.h>
#include <unistd.h>
#include <array>
namespace free_games {
namespace fs=std::filesystem;
bool https(const std::string& s){return s.rfind("https://",0)==0 && s.size()<2048 && s.size()>8 && s.find_first_of("\r\n\t @\\")==std::string::npos;}
bool safeRelative(const std::string& s){
 for(unsigned char c:s)if(c<32 || c==127)return false;
 if(s.empty() || s.size()>512 || s.front()=='/' || s.find_first_of("\\:\r\n")!=std::string::npos)return false;
 for(const auto& p:fs::path(s))if(p=="." || p==".." || p.empty() || p.string().front()=='.')return false;
 return true;
}
static void require(bool value,const char* why){if(!value)throw std::runtime_error(why);}
static std::string string(const ServiceJson& j,const char* key){auto raw=j.get(key,false);if(!raw.empty() && raw.front()!='"')throw std::runtime_error("Catalog field must be a string");return j.get(key);}
void validateEntry(const Entry& e){
  require(emulator_tests::safeName(e.id) && e.id.front()!='.' && !e.system.empty() && e.system.size()<=128,"Invalid or duplicate free game ID");
  require(!e.title.empty() && e.title.size()<=256 && !e.version.empty() && e.version.size()<=64 && e.description.size()<=8192 && e.developer.size()<=256 && e.genre.size()<=128,"Invalid free game metadata");
  auto legal=e.license;std::transform(legal.begin(),legal.end(),legal.begin(),[](unsigned char c){return std::tolower(c);});require(legal!="none" && legal!="unknown" && legal!="unlicensed" && legal!="n/a" && legal.find_first_not_of(" \t\r\n")!=std::string::npos,"Missing verified license");
  require(!e.license.empty() && e.license.size()<=256 && e.license!="unknown" && e.license!="unlicensed" && !e.notice.empty() && e.notice.size()<=65536 && https(e.licenseUrl) && https(e.source),"Free game license/source not verified");
  require(https(e.url) && (e.screenshot.empty() || https(e.screenshot)) && (e.cover.empty() || https(e.cover)) && e.sha256.size()==64 && e.sha256.find_first_not_of("0123456789abcdef")==std::string::npos,"Invalid free game download");
  require(e.bytes>0 && e.bytes<=256ULL*1024*1024 && e.unpackedBytes>=e.bytes && e.unpackedBytes<=512ULL*1024*1024,"Invalid package size limits");
  require((e.coverWidth==0 && e.coverHeight==0) || (e.coverWidth>=32 && e.coverHeight>=32 && e.coverWidth<=2048 && e.coverHeight<=2048 && double(e.coverWidth)/e.coverHeight>=.25 && double(e.coverWidth)/e.coverHeight<=4),"Invalid cover format");
  require(safeRelative(e.launchFile) && ((e.archive=="none" && e.mode=="direct") || (e.archive=="zip" && (e.mode=="extract" || e.mode=="keep"))),"Unsupported free game installation");
  require(e.mode!="keep" || std::filesystem::path(e.launchFile).extension()==".zip","Compressed packages must retain a ZIP extension");
  require(e.mediaType.empty() || e.mediaType=="video","Unsupported catalog media type");
  if(e.mediaType=="video"){
   require(e.system=="demoscene" && e.mode=="direct" && demo_scene::videoContent(e.launchFile) && e.demoCycles.empty(),"Invalid demo video installation");
   require(e.releaseDate.size()==14 && e.releaseDate.find_first_not_of("0123456789")==std::string::npos,"Invalid video release year");
  }
  if(!e.demoCycles.empty()){
   require(e.system=="demoscene" && e.launchFile.find('/')==std::string::npos && (e.demoCycles=="auto" || e.demoCycles=="max" || (e.demoCycles.size()<=7 && e.demoCycles.find_first_not_of("0123456789")==std::string::npos && std::stoul(e.demoCycles)>=100 && std::stoul(e.demoCycles)<=1000000)),"Invalid demo cycles");
   require(e.demoCpuCore.empty() || e.demoCpuCore=="auto" || e.demoCpuCore=="dynamic" || e.demoCpuCore=="normal" || e.demoCpuCore=="simple","Invalid demo CPU core");
   require(e.demoSoundCard=="sbpro2" || e.demoSoundCard=="sb16" || e.demoSoundCard=="sb2","Invalid demo sound card");
   require(e.releaseDate.size()==14 && e.releaseDate.find_first_not_of("0123456789")==std::string::npos,"Invalid demo release date");
  }
  for(const auto& entry:e.coreLaunch)require(emulator_tests::safeName(entry.first) && safeRelative(entry.second),"Invalid core launch file");
}
Catalog parse(const std::string& text){
 require(!text.empty() && text.size()<=2*1024*1024,"Free games catalog too large or empty");StrictCatalogJson validation(text);ServiceJson root(text);require(root.get("schema_version",false)=="1","Unsupported free games catalog schema");
 Catalog out;out.version=string(root,"catalog_version");require(!out.version.empty() && out.version.size()<=64,"Invalid catalog version");
 require(!root.get("games",false).empty() && root.get("games",false).front()=='[',"Catalog games must be an array");std::set<std::string> ids;
 for(const auto& value:root.array("games",4096)){
  auto j=value.object("value");Entry e;e.id=string(j,"id");e.title=string(j,"title");e.system=string(j,"system");e.description=string(j,"description");e.genre=string(j,"genre");e.developer=string(j,"developer");e.license=string(j,"license");e.licenseUrl=string(j,"license_url");e.notice=string(j,"license_notice");e.source=string(j,"source_url");e.url=string(j,"download_url");e.sha256=string(j,"sha256");e.archive=string(j,"archive_type");e.mode=string(j,"install_mode");e.launchFile=string(j,"launch_file");e.version=string(j,"version");e.screenshot=string(j,"screenshot_url");e.cover=string(j,"cover_url");e.demoCycles=string(j,"demo_cycles");e.demoSoundCard=string(j,"demo_sound_card");e.demoCpuCore=string(j,"demo_cpu_core");e.releaseDate=string(j,"release_date");e.mediaType=string(j,"media_type");require((j.get("cover_width",false).empty() && j.get("cover_height",false).empty()) || (j.number("cover_width")>=32 && j.number("cover_height")>=32 && j.number("cover_width")<=2048 && j.number("cover_height")<=2048),"Invalid cover format");e.coverWidth=j.number("cover_width");e.coverHeight=j.number("cover_height");e.bytes=j.number("download_bytes");e.unpackedBytes=j.number("max_unpacked_bytes");
  require(ids.insert(e.id).second,"Duplicate Free Game ID");
  for(const auto& option:j.array("core_launch",16)){
   auto v=option.object("value");const auto core=string(v,"core"),path=string(v,"launch_file");require(emulator_tests::safeName(core) && safeRelative(path) && e.coreLaunch.emplace(core,path).second,"Invalid core-specific launch format");
  }
  validateEntry(e);out.games.push_back(std::move(e));
 }return out;
}
Catalog load(const fs::path& path){
 std::error_code ec;if(fs::is_symlink(fs::symlink_status(path,ec)))throw std::runtime_error("Unsafe catalog cache file");
 std::ifstream input(path,std::ios::binary);if(!input)throw std::runtime_error("Free games catalog unavailable");std::string text;std::array<char,8192> buffer{};
 while(input){input.read(buffer.data(),buffer.size());text.append(buffer.data(),input.gcount());if(text.size()>2*1024*1024)throw std::runtime_error("Free games catalog too large");}return parse(text);
}
void refresh(const std::string& url,const fs::path& cache,Transfer transfer){
 if(!https(url))throw std::runtime_error("Set an HTTPS catalog URL first");std::string text;
 transfer(url,[&](const char* p,std::size_t n){if(n>2*1024*1024-text.size())throw std::runtime_error("Free games catalog too large");text.append(p,n);},30,{});parse(text);
 fs::create_directories(cache.parent_path());auto temp=cache.string()+".XXXXXX";const int fd=mkstemp(temp.data());if(fd<0)throw std::runtime_error("Cannot cache free games catalog");
 bool ok=true;std::size_t done=0;while(done<text.size()){auto n=write(fd,text.data()+done,text.size()-done);if(n<0 && errno==EINTR)continue;if(n<=0){ok=false;break;}done+=n;}if(fsync(fd))ok=false;close(fd);
 if(!ok || rename(temp.c_str(),cache.c_str())){unlink(temp.c_str());throw std::runtime_error("Cannot publish catalog cache");}
}
}
