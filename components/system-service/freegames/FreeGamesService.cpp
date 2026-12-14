#include "FreeGames.h"
#include "../ServiceJson.h"
#include "../testsuite/TestCatalog.h"
#include "config/ESSystemsParser.h"
#include "library/FreeGameIndex.h"
#include "library/RomScanner.h"
#include <fstream>
#include <set>
#include <openssl/evp.h>
#include <algorithm>
#include <optional>
#include <sstream>
#include <fcntl.h>
#include <unistd.h>
#include <iostream>
namespace free_games {
namespace fs=std::filesystem;
namespace {
std::string arg(const std::map<std::string,std::string>& a,const char* key){auto found=a.find(key);return found==a.end()?"":found->second;}
void atomic(pugi::xml_document& doc,const fs::path& path){auto temp=path.string()+".XXXXXX";const int fd=mkstemp(temp.data());if(fd<0)throw std::runtime_error("Cannot save Free Games settings");std::ostringstream output;doc.save(output,"",pugi::format_raw);const auto text=output.str();std::size_t done=0;bool ok=true;while(done<text.size()){auto n=write(fd,text.data()+done,text.size()-done);if(n<0 && errno==EINTR)continue;if(n<=0){ok=false;break;}done+=n;}if(fsync(fd))ok=false;close(fd);if(!ok || rename(temp.c_str(),path.c_str())){unlink(temp.c_str());throw std::runtime_error("Cannot save Free Games settings");}}
std::string imageName(const std::string& url){unsigned char bytes[32];unsigned size=0;if(!EVP_Digest(url.data(),url.size(),bytes,&size,EVP_sha256(),nullptr) || size!=32)throw std::runtime_error("Screenshot cache unavailable");const char* hex="0123456789abcdef";std::string name="image-";for(unsigned i=0;i<12;++i){name+=hex[bytes[i]>>4];name+=hex[bytes[i]&15];}return name+".image";}
void trimImages(const fs::path& state,const fs::path& keep){
 std::vector<std::pair<fs::file_time_type,fs::path>> entries;std::uint64_t bytes=0;std::error_code ec;
 for(fs::directory_iterator it(state,ec),end;!ec && it!=end;it.increment(ec))if(it->is_regular_file(ec) && !it->is_symlink(ec) && it->path().extension()==".image"){
  bytes+=it->file_size(ec);entries.emplace_back(it->last_write_time(ec),it->path());if(entries.size()>4096)break;
 }
 std::sort(entries.begin(),entries.end());std::size_t count=entries.size();for(const auto& entry:entries){if(bytes<=32*1024*1024 && count<=128)break;if(entry.second==keep)continue;const auto size=fs::file_size(entry.second,ec);if(!ec && fs::remove(entry.second,ec)){bytes-=size;--count;}}
}
std::string lower(std::string s){std::transform(s.begin(),s.end(),s.begin(),[](unsigned char c){return std::tolower(c);});return s;}
}
fs::path previewFile(const Entry& e,const fs::path& state){return state/imageName(e.cover.empty()?e.screenshot:e.cover);}
void fetchPreview(const Entry& e,const fs::path& state){
 if(e.screenshot.empty() && e.cover.empty())return;const auto target=previewFile(e,state);
 if(!fs::is_regular_file(target)){
   std::string data;https_stream::get(e.cover.empty()?e.screenshot:e.cover,[&](const char* p,std::size_t n){if(n>2*1024*1024-data.size())throw std::runtime_error("Screenshot exceeds size limit");data.append(p,n);},15);
   auto pattern=target.string()+".XXXXXX";int fd=mkstemp(pattern.data());if(fd<0)throw std::runtime_error("Cannot cache screenshot");std::size_t done=0;while(done<data.size()){auto n=write(fd,data.data()+done,data.size()-done);if(n<=0){close(fd);unlink(pattern.c_str());throw std::runtime_error("Cannot cache screenshot");}done+=n;}close(fd);if(rename(pattern.c_str(),target.c_str())){unlink(pattern.c_str());throw std::runtime_error("Cannot publish screenshot");}

 }trimImages(state,target);
}
void handle(pugi::xml_node out,const std::map<std::string,std::string>& args){
 const auto scope=arg(args,"--scope");
 const auto operation=arg(args,"--operation"),id=arg(args,"--key");const fs::path preferences=arg(args,"--preferences");if(preferences.empty())throw std::runtime_error("Free Games configuration unavailable");
 const auto state=preferences/"free-games";std::error_code ec;if(fs::is_symlink(fs::symlink_status(state,ec)))throw std::runtime_error("Unsafe Free Games cache folder");fs::create_directories(state);
 const auto settingsFile=preferences/"launcher.xml";pugi::xml_document settings;if(fs::is_regular_file(settingsFile) && fs::file_size(settingsFile)<=1024*1024)settings.load_file(settingsFile.c_str());auto config=settings.child("launcher");if(!config)config=settings.append_child("launcher");
 const bool enabled=!config.child("freeGamesEnabled") || config.child("freeGamesEnabled").text().as_bool(true),network=!config.child("freeGamesNetwork") || config.child("freeGamesNetwork").text().as_bool(true),onlyInstalled=config.child("freeGamesInstalledOnly").text().as_bool(false);
 constexpr auto defaultUrl="https://raw.githubusercontent.com/navy1978/retrorun-free-games/main/catalog.json";
 const auto url=std::string(config.child("freeGamesUrl").text().as_string(defaultUrl));
 out.append_attribute("enabled")=enabled;out.append_attribute("network")=network;out.append_attribute("installedOnly")=onlyInstalled;out.append_attribute("url")=url.c_str();
 if(operation=="freegames-setting"){
  const auto key=arg(args,"--key"),value=arg(args,"--value");if(key!="freeGamesEnabled" && key!="freeGamesNetwork" && key!="freeGamesInstalledOnly" && key!="freeGamesUrl")throw std::runtime_error("Invalid Free Games setting");
  if(key=="freeGamesUrl"){if(!value.empty() && !https(value))throw std::runtime_error("Catalog address must use HTTPS");}else if(value!="true" && value!="false")throw std::runtime_error("Invalid Free Games preference");
  auto node=config.child(key.c_str());if(!node)node=config.append_child(key.c_str());node.text().set(value.c_str());atomic(settings,settingsFile);return;
 }
 if(!enabled && scope!="library")throw std::runtime_error("Online catalog is disabled; enable it in Free Games settings");
 const auto cache=state/"catalog.json";
 const fs::path manifest=arg(args,"--manifest");
 if(operation=="freegames-refresh"){if(!network)throw std::runtime_error("Network downloads are disabled");refresh(url,cache);}
 if(operation=="freegames-catalog" && network){
  try{refresh(url,cache);}catch(const std::exception&){/* The bundled or cached index can still be browsed. */}
 }
 Catalog catalog;bool cached=false;
 try{catalog=load(cache);cached=true;}catch(...){catalog=load(manifest);}
 // The stock online catalog may predate the firmware's bundled entries.
 if(cached && url==defaultUrl){
  std::optional<Catalog> bundled;
  try{bundled=load(manifest);}catch(const std::exception&){}
  if(bundled)for(auto& entry:bundled->games){
   const auto sameId=[&](const Entry& existing){return existing.id==entry.id;};
   if(std::none_of(catalog.games.begin(),catalog.games.end(),sameId))
    catalog.games.push_back(std::move(entry));
  }
 }
 out.append_attribute("cached")=cached;out.append_attribute("version")=catalog.version.c_str();
 const auto systemsFile=arg(args,"--systems");const auto systemsDirectory=fs::absolute(systemsFile).parent_path();const auto systems=ESSystemsParser().parse(systemsFile);
 auto systemFor=[&](const Entry& e)->const System*{auto found=std::find_if(systems.begin(),systems.end(),[&](const auto& s){return s.name==e.system;});return found==systems.end()?nullptr:&*found;};
 auto pathFor=[&](const Entry& e,const System& system){pugi::xml_document index;auto root=RomScanner::resolveRomPath(system,systemsDirectory);if(free_game_index::load(index,root)){auto item=index.child("freeGames").find_child_by_attribute("game","id",e.id.c_str());if(auto game=free_game_index::game(root,item))return game->path;}return std::string{};};
 auto emit=[&](const Entry& e,const System& s){auto node=out.append_child("game");const auto candidate=pathFor(e,s);const bool present=!candidate.empty() && installed(e,s,systemsDirectory,false),current=present && installed(e,s,systemsDirectory);const auto path=present?candidate:std::string{};node.append_attribute("id")=e.id.c_str();node.append_attribute("system")=s.name.c_str();node.append_attribute("systemName")=s.fullName.c_str();node.append_attribute("title")=e.title.c_str();node.append_attribute("description")=e.description.c_str();node.append_attribute("genre")=e.genre.c_str();node.append_attribute("developer")=e.developer.c_str();node.append_attribute("license")=e.license.c_str();node.append_attribute("licenseUrl")=e.licenseUrl.c_str();node.append_attribute("source")=e.source.c_str();node.append_attribute("version")=e.version.c_str();node.append_attribute("bytes")=static_cast<unsigned long long>(e.bytes);node.append_attribute("path")=path.c_str();node.append_attribute("installed")=present;node.append_attribute("update")=present && !current;if(!e.cover.empty() || !e.screenshot.empty()){
  const auto cachedPreview=previewFile(e,state);
  const auto bundledPreview=manifest.parent_path()/"previews"/cachedPreview.filename();
  if(fs::is_regular_file(bundledPreview,ec))node.append_attribute("image")=bundledPreview.c_str();
  else if(fs::is_regular_file(cachedPreview,ec))node.append_attribute("image")=cachedPreview.c_str();
 }return node;};
 if(operation=="freegames-list" || operation=="freegames-refresh" || operation=="freegames-catalog"){
  const auto filter=arg(args,"--system"),query=lower(arg(args,"--query"));unsigned total=0,emitted=0;unsigned offset=0;try{const auto text=arg(args,"--offset");if(!text.empty())offset=std::stoul(text);}catch(...){throw std::runtime_error("Invalid catalog page");}
  std::set<std::string> available;
  for(const auto& e:catalog.games){const auto* s=systemFor(e);if(!s)continue;available.insert(s->name);if(!filter.empty() && s->name!=filter)continue;if(!query.empty() && lower(e.title).find(query)==std::string::npos)continue;if((scope=="library" || (scope.empty() && onlyInstalled)) && !installed(e,*s,systemsDirectory,false))continue;if(total++>=offset && emitted<50){emit(e,*s);++emitted;}}
  for(const auto& system:systems)if(available.count(system.name)){auto node=out.append_child("system");node.append_attribute("id")=system.name.c_str();node.append_attribute("name")=system.fullName.c_str();}out.append_attribute("total")=total;out.append_attribute("offset")=offset;return;
 }
 const auto found=std::find_if(catalog.games.begin(),catalog.games.end(),[&](const auto& e){return e.id==id;});if(found==catalog.games.end())throw std::runtime_error("Unknown Free Game");const auto& e=*found;const auto* system=systemFor(e);if(!system)throw std::runtime_error("This system is not configured");
 if(operation=="freegames-artwork"){if(!network)throw std::runtime_error("Network downloads are disabled");enrich(e,*system,systemsDirectory);emit(e,*system);return;}
 if(operation=="freegames-cleanup"){cleanupInterrupted(*system,systemsDirectory);return;}
 if(operation=="freegames-details"){auto node=emit(e,*system);node.append_child("notice").text().set(e.notice.c_str());return;}
 if(operation=="freegames-remove"){removeInstalled(e,*system,systemsDirectory);emit(e,*system);return;}
 if(operation=="freegames-install"){
  if(!network || !enabled)throw std::runtime_error("Network downloads are disabled");if(installed(e,*system,systemsDirectory) && arg(args,"--overwrite")!="true"){emit(e,*system);return;}
  std::uint64_t previous=UINT64_MAX;install(e,*system,systemsDirectory,[&](auto now,auto total){const auto percent=total?now*100/total:0;if(percent!=previous){previous=percent;std::cout<<"RETRORUN_PROGRESS "<<now<<' '<<total<<'\n'<<std::flush;}return true;});auto node=emit(e,*system);node.append_child("notice").text().set(e.notice.c_str());return;
 }
 if(operation=="freegames-preview"){
  if(!network)return;fetchPreview(e,state);emit(e,*system);return;
 }

 throw std::runtime_error("Unsupported Free Games operation");
}
}
