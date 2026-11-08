#include "DemoScene.h"
#include "LibraryServiceIo.h"
#include "config/ESSystemsParser.h"
#include "config/GamelistParser.h"
#include "library/RomScanner.h"
#include "library/LibraryCache.h"
#include "library/RecentGames.h"
#include "library/DemoScenePaths.h"
#include "library/FreeGameIndex.h"
#include "launch/GameLauncher.h"
#include "config/config_file.h"
#include <algorithm>
#include <fstream>
#include <sstream>
#include <set>
#include <chrono>
namespace demoscene {
namespace fs=std::filesystem;
namespace {
std::string lower(std::string s){for(auto& c:s)if(c>='A'&&c<='Z')c+=32;return s;}
std::string hash(const std::string& s){std::uint64_t v=14695981039346656037ULL;for(unsigned char c:s){v^=c;v*=1099511628211ULL;}return std::to_string(v);}
std::string arg(const std::map<std::string,std::string>& a,const char* key){auto found=a.find(key);return found==a.end()?"":found->second;}
bool regular(const fs::path& p){std::error_code ec;return !fs::is_symlink(fs::symlink_status(p,ec)) && fs::is_regular_file(p,ec) && !ec;}
pugi::xml_node read(pugi::xml_document& doc,const fs::path& p,std::uintmax_t limit=65536){if(!fs::exists(p))return {};if(!regular(p)||fs::file_size(p)>limit||!doc.load_file(p.c_str()))throw std::runtime_error("Invalid demo metadata: "+p.filename().string());return doc.document_element();}
fs::path inside(const fs::path& folder,const std::string& value){
 fs::path relative(value);if(value.empty()||value.size()>512||relative.is_absolute()||value.find_first_of("\\:\r\n")!=std::string::npos)throw std::runtime_error("Invalid demo executable path");auto out=folder;
 for(const auto& part:relative){if(part=="..")throw std::runtime_error("Demo executable escapes its folder");if(part==".")continue;out/=part;if(fs::is_symlink(fs::symlink_status(out)))throw std::runtime_error("Demo executable cannot be a symbolic link");}
 if(!regular(out))throw std::runtime_error("Demo executable not found: "+value);return fs::absolute(out).lexically_normal();
}
bool executable(const fs::path& p){const auto ext=lower(p.extension().string());return demo_scene::videoContent(p)||ext==".exe"||ext==".com"||ext==".bat"||ext==".conf"||ext==".zip"||ext==".dosz";}
void option(std::map<std::string,std::string>& values,const std::string& key,const std::string& value){
 static const std::set<std::string> allowed{"dosbox_pure_cycles","dosbox_pure_cycles_max","dosbox_pure_cycles_scale","dosbox_pure_sblaster_type","dosbox_pure_sblaster_conf","dosbox_pure_aspect_correction","dosbox_pure_machine","dosbox_pure_memory_size","dosbox_pure_audiorate","dosbox_pure_menu_time","dosbox_pure_cpu_type","dosbox_pure_cpu_core","dosbox_pure_conf","dosbox_pure_gus"};
 if(!allowed.count(key)||value.empty()||value.size()>128||std::any_of(value.begin(),value.end(),[](unsigned char c){return c<32||c==127;}))throw std::runtime_error("Unsupported demo core option: "+key);
 if(key=="dosbox_pure_cycles" && value!="auto" && value!="max"){int cycles=0;if(!rr::config::parseInteger(value,100,1000000,cycles))throw std::runtime_error("Invalid demo CPU cycles");}
 values[key]=value;
}
std::string stamp(const fs::path& p){std::error_code ec;auto t=fs::last_write_time(p,ec);if(ec)return "missing";return std::to_string(std::chrono::duration_cast<std::chrono::microseconds>(t.time_since_epoch()).count())+":"+(regular(p)?std::to_string(fs::file_size(p)):"dir");}
System baseSystem(const fs::path& systems){auto list=ESSystemsParser().parse(systems.string());for(const auto& s:list)if(s.retroRun && (lower(s.name)=="dos"||lower(s.name)=="msdos"))return s;for(const auto& s:list)if(s.retroRun)return s;throw std::runtime_error("RetroRun is not configured for native core launching.");}
}
fs::path libraryPath(const fs::path& systems,const fs::path& preferences){return demo_scene::libraryPath(systems,preferences);}
std::vector<Entry> scan(const fs::path& configured){
 std::vector<Entry> entries;std::error_code ec;if(!fs::exists(configured,ec))return entries;if(!fs::is_directory(configured,ec)||ec)throw std::runtime_error("Demo library is not a readable directory");const auto root=fs::canonical(configured);
 pugi::xml_document validatedMetadata;read(validatedMetadata,root/"gamelist.xml",4*1024*1024);
 const auto metadata=GamelistParser().parse(root/"gamelist.xml");std::vector<fs::path> folders;unsigned visited=0;
 for(const auto& file:fs::directory_iterator(root)){if(++visited>8192)throw std::runtime_error("Demo library directory limit reached");if(!file.is_symlink() && file.is_directory() && file.path().filename().string().front()!='.')folders.push_back(file.path());if(folders.size()>4096)throw std::runtime_error("Demo library limit reached");}
 pugi::xml_document installed;
 if(free_game_index::load(installed,root))for(auto item:installed.child("freeGames").children("game"))if(auto game=free_game_index::game(root,item))folders.push_back(fs::path(game->path).parent_path());
 std::sort(folders.begin(),folders.end());folders.erase(std::unique(folders.begin(),folders.end()),folders.end());std::size_t metadataBytes=0;
 for(const auto& folder:folders){Entry entry;entry.folder=folder;
  try{
   pugi::xml_document sidecar;auto launch=read(sidecar,folder/"demo.xml");if(launch && std::string(launch.name())!="demo")throw std::runtime_error("Expected <demo> in demo.xml");
   const std::string requestedCore=launch.child_value("core");if(!requestedCore.empty() && requestedCore!="dosbox_pure" && requestedCore!="dosbox_pure_libretro" && requestedCore!="dosbox_pure_libretro.so")throw std::runtime_error("Demo Scene supports DOSBox Pure only");
   if(auto cycles=launch.child("cycles"))option(entry.options,"dosbox_pure_cycles",cycles.text().as_string());
   for(auto node:launch.child("options").children("option"))option(entry.options,node.attribute("key").value(),node.attribute("value").value());
   std::string selected=launch.child_value("executable");if(selected.empty())selected=launch.child_value("content");
   if(selected.empty())for(const auto& item:metadata)if(fs::path(item.first).parent_path()==folder && executable(item.first)){if(!selected.empty())throw std::runtime_error("Choose the startup executable in demo.xml");selected=fs::path(item.first).filename().string();}
   if(selected.empty()){std::vector<fs::path> candidates;unsigned count=0;for(const auto& item:fs::directory_iterator(folder)){if(++count>4096)throw std::runtime_error("Demo folder file limit reached");if(regular(item.path()) && executable(item.path()))candidates.push_back(item.path());}if(candidates.size()!=1){if(candidates.empty() && !launch)continue;throw std::runtime_error("Choose the startup executable in demo.xml");}selected=candidates.front().filename().string();}
   const auto path=inside(folder,selected);if(!executable(path))throw std::runtime_error("Unsupported DOS demo content type");entry.game.path=path.string();
   auto found=metadata.find(path.string());if(found==metadata.end())found=metadata.find(folder.string());if(found!=metadata.end())entry.game=found->second;
   if(regular(folder/"metadata.xml")){if(fs::file_size(folder/"metadata.xml")>1024*1024)throw std::runtime_error("Demo metadata exceeds size limit");auto local=GamelistParser().parse(folder/"metadata.xml");auto item=local.find(path.string());if(item!=local.end())entry.game=item->second;}
   entry.game.path=path.string();if(entry.game.image.empty() && regular(folder/"cover.png"))entry.game.image=(folder/"cover.png").string();
  }catch(const std::exception& error){entry.error=error.what();entry.game.path=folder.string();}
  if(entry.game.name.empty())entry.game.name=folder.filename().string();entry.game.systemId="demoscene";entry.game.systemTitle="DEMO SCENE";entry.game.logicalRoot=configured.string();entry.game.relativePath=fs::path(entry.game.path).lexically_relative(root).generic_string();entry.game.artworkOrigin=entry.game.image.empty()?ArtworkOrigin::Absent:ArtworkOrigin::Original;metadataBytes+=entry.game.name.size()+entry.game.path.size()+entry.game.description.size()+entry.game.developer.size()+entry.game.image.size()+entry.game.video.size();if(metadataBytes>8*1024*1024)throw std::runtime_error("Demo metadata limit reached");entries.push_back(std::move(entry));
 }
 std::sort(entries.begin(),entries.end(),[](const auto& a,const auto& b){return lower(a.game.name)<lower(b.game.name);});return entries;
}
LaunchRequest prepare(const Entry& entry,const fs::path& systems,const fs::path& preferences){
 if(!entry.error.empty())throw std::runtime_error(entry.error);if(demo_scene::videoContent(entry.game.path))throw std::runtime_error("Video productions use the Media player");auto system=baseSystem(systems);auto& native=*system.retroRun;native.core="dosbox_pure_libretro.so";
 auto resolve=[&](const std::string& path){System location;location.path=path;return RomScanner::resolveRomPath(location,systems.parent_path());};
 if(!fs::is_regular_file(resolve(native.userCores)/native.core) && !fs::is_regular_file(resolve(native.systemCores)/native.core))throw std::runtime_error("DOSBox Pure core not found.");
 rr::config::Document configuration;std::string error;
 if(!native.config.empty() && fs::file_size(resolve(native.config))>1024*1024)throw std::runtime_error("Base RetroRun configuration exceeds limit");
 if(!native.config.empty() && !rr::config::load(resolve(native.config).string(),configuration,error))throw std::runtime_error("Cannot read base RetroRun configuration");
 configuration.values["retrorun_pixel_perfect"]="false";configuration.values["retrorun_aspect_ratio"]="auto";configuration.values["dosbox_pure_aspect_correction"]="true";configuration.values["dosbox_pure_menu_time"]="0";
 for(const auto& item:entry.options)configuration.values[item.first]=item.second;
 std::ostringstream text;for(const auto& item:configuration.values)text<<item.first<<" = "<<rr::config::encodeValue(item.second)<<'\n';
 const auto settings=preferences/"demoscene"/"launch.cfg";library_service::atomicWrite(text.str(),settings);native.config=settings.string();
 // Pure normally redirects writes to its save directory, never alter demo assets.
 native.saveDirectory=(preferences/"demoscene/saves").string();return GameLauncher().prepare(system,entry.game,systems.parent_path());
}
void handle(pugi::xml_node out,const std::map<std::string,std::string>& args){
 const auto systems=fs::absolute(arg(args,"--systems")),preferences=fs::absolute(arg(args,"--config"));const auto operation=arg(args,"--operation");
 if(operation=="demoscene-setting"){
  const auto value=arg(args,"--query");if(value.empty()||value.size()>4096||value.find_first_of("\r\n")!=std::string::npos)throw std::runtime_error("Invalid demo library path");pugi::xml_document settings;read(settings,preferences/"launcher.xml",1024*1024);auto root=settings.child("launcher");if(!root)root=settings.append_child("launcher");auto node=root.child("demoScenePath");if(!node)node=root.append_child("demoScenePath");node.text().set(value.c_str());library_service::atomicSave(settings,preferences/"launcher.xml");return;
 }
 const auto root=libraryPath(systems,preferences);out.append_attribute("root")=root.c_str();
 std::vector<Entry> entries;LibraryCache cache(preferences/"demoscene/cache");std::string revision=stamp(root)+stamp(root/"gamelist.xml")+stamp(root/"Free Games/.retrorun-free-games.xml");std::vector<std::string> stamps;std::error_code ec;unsigned seen=0;
 if(fs::is_directory(root,ec))for(const auto& folder:fs::directory_iterator(root)){if(++seen>8192)throw std::runtime_error("Demo library directory limit reached");if(!folder.is_symlink()&&folder.is_directory())stamps.push_back(folder.path().filename().string()+stamp(folder.path())+stamp(folder.path()/"demo.xml")+stamp(folder.path()/"metadata.xml"));}
 std::sort(stamps.begin(),stamps.end());for(const auto& value:stamps)revision+=value;
 auto cached=operation=="demoscene-list" && arg(args,"--refresh")!="true"?cache.load(root.string(),hash(revision)):std::nullopt;
 if(cached){for(auto& game:*cached){Entry entry;entry.folder=fs::path(game.path).parent_path();entry.game=std::move(game);entries.push_back(std::move(entry));}}else{entries=scan(root);std::vector<Game> games;bool valid=true;for(const auto& entry:entries){games.push_back(entry.game);valid&=entry.error.empty();}if(valid && operation=="demoscene-list")cache.save(root.string(),hash(revision),games);}

 if(operation=="demoscene-prepare"){
  const auto selected=std::find_if(entries.begin(),entries.end(),[&](const auto& e){return e.game.path==arg(args,"--rom");});if(selected==entries.end())throw std::runtime_error("Demo no longer exists; refresh the library");const auto request=prepare(*selected,systems,preferences);out.append_attribute("rom")=selected->game.path.c_str();auto launch=out.append_child("launch");launch.append_attribute("workingDirectory")=request.workingDirectory.c_str();launch.append_attribute("core")=request.corePath.c_str();launch.append_attribute("systemDirectory")=request.systemDirectory.c_str();for(const auto& value:request.arguments)launch.append_child("arg").text().set(value.c_str());return;
 }
 if(operation!="demoscene-list")throw std::runtime_error("Invalid demo operation");
 const auto recent=RecentGames::load(preferences/"activity.xml");for(const auto& entry:entries){const auto& g=entry.game;auto node=out.append_child("game");node.append_attribute("path")=g.path.c_str();node.append_attribute("name")=g.name.c_str();node.append_attribute("developer")=g.developer.c_str();node.append_attribute("date")=g.releaseDate.c_str();node.append_attribute("image")=g.image.c_str();node.append_attribute("video")=g.video.c_str();node.append_attribute("favorite")=g.favorite;node.append_attribute("description")=g.description.c_str();node.append_attribute("relative")=g.relativePath.c_str();node.append_attribute("error")=entry.error.c_str();for(const auto& item:recent)if(item.system=="demoscene"&&item.path==g.path){node.append_attribute("played")=static_cast<unsigned long long>(item.launched);break;}}
}
}
