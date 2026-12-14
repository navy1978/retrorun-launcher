#include "FreeGames.h"
#include "library/DemoScenePaths.h"
#include "library/FreeGameIndex.h"
#include "platform/GameStorages.h"
#include "platform/StorageMountGuard.h"
#include <algorithm>
#include <iostream>
namespace free_games {
void handleDemoScene(pugi::xml_node out,const std::map<std::string,std::string>& args){
 namespace fs=std::filesystem;
 const auto arg=[&](const char* key){auto i=args.find(key);return i==args.end()?std::string{}:i->second;};
 const fs::path preferences=arg("--preferences"),systems=fs::absolute(arg("--systems"));
 if(preferences.empty())throw std::runtime_error("Demo Scene preferences unavailable");
 const auto state=preferences/"demoscene/catalog";std::error_code ec;
 if(fs::is_symlink(fs::symlink_status(state,ec)))throw std::runtime_error("Unsafe demo catalog cache");fs::create_directories(state);
 pugi::xml_document settings;const auto settingsFile=preferences/"launcher.xml";
 if(fs::exists(settingsFile) && (fs::file_size(settingsFile)>1024*1024 || !settings.load_file(settingsFile.c_str())))throw std::runtime_error("Invalid launcher settings");
 const auto config=settings.child("launcher");const bool network=!config.child("freeGamesNetwork") || config.child("freeGamesNetwork").text().as_bool(true);
 const auto url=std::string(config.child_value("demoSceneCatalogUrl"));const auto operation=arg("--operation");
 const auto cache=state/"catalog.json";
 if(operation=="demoscene-catalog-refresh" && !url.empty()){if(!network)throw std::runtime_error("Network downloads are disabled");refresh(url,cache);}
 Catalog catalog;if(url.empty())catalog=load(arg("--manifest"));else try{catalog=load(cache);}catch(...){catalog=load(arg("--manifest"));}
 System system;system.name="demoscene";system.fullName="DEMO SCENE";system.path=demo_scene::libraryPath(systems,preferences).string();system.extensions={".exe",".com",".bat",".conf",".zip",".dosz",".mp4",".webm",".mkv",".mov",".avi",".mpg",".mpeg"};
 // A download destination is independent of the active game catalog. Accept
 // only the configured library or a currently discovered card's demo folder.
 if((operation=="demoscene-catalog-install" || operation=="demoscene-catalog-cleanup") && !arg("--root").empty()){
  const fs::path requested=arg("--root");bool allowed=requested.is_absolute() && requested.lexically_normal()==fs::path(system.path).lexically_normal();
  for(const auto& card:GameStorages::discover())if(requested.is_absolute() && requested.lexically_normal()==(card.root/"demoscene").lexically_normal())allowed=true;
  if(!allowed)throw std::runtime_error("Invalid demo download destination");system.path=requested.lexically_normal().string();
 }
 auto pathFor=[&](const Entry& entry){pugi::xml_document index;if(free_game_index::load(index,system.path)){auto item=index.child("freeGames").find_child_by_attribute("game","id",entry.id.c_str());if(auto game=free_game_index::game(system.path,item))return game->path;}return std::string{};};
 const auto bundledPreview=[&](const Entry& entry){const auto path=fs::path(arg("--manifest")).parent_path()/"previews"/(entry.id+".png");return fs::is_regular_file(path)?path:fs::path{};};
 auto emit=[&](const Entry& entry){auto node=out.append_child("game");const bool present=installed(entry,system,systems.parent_path(),false);node.append_attribute("id")=entry.id.c_str();node.append_attribute("video")=entry.mediaType=="video";node.append_attribute("hasPreview")=!entry.cover.empty() || !entry.screenshot.empty();const auto bundled=bundledPreview(entry);const auto preview=bundled.empty()?previewFile(entry,state):bundled;if(fs::is_regular_file(preview))node.append_attribute("image")=preview.c_str();node.append_attribute("name")=entry.title.c_str();node.append_attribute("developer")=entry.developer.c_str();node.append_attribute("date")=entry.releaseDate.c_str();node.append_attribute("description")=entry.description.c_str();node.append_attribute("license")=entry.license.c_str();node.append_attribute("licenseUrl")=entry.licenseUrl.c_str();node.append_attribute("source")=entry.source.c_str();node.append_attribute("bytes")=static_cast<unsigned long long>(entry.bytes);node.append_attribute("installed")=present;node.append_attribute("path")=(present?pathFor(entry):std::string{}).c_str();node.append_child("notice").text().set(entry.notice.c_str());};
 out.append_attribute("catalog")=true;out.append_attribute("root")=system.path.c_str();out.append_attribute("network")=network;
 if(operation=="demoscene-catalog-list" || operation=="demoscene-catalog-refresh"){
  for(const auto& entry:catalog.games)if(entry.system=="demoscene" && (!entry.demoCycles.empty() || entry.mediaType=="video"))emit(entry);return;
 }
 auto found=std::find_if(catalog.games.begin(),catalog.games.end(),[&](const auto& e){return e.id==arg("--key") && e.system=="demoscene" && (!e.demoCycles.empty() || e.mediaType=="video");});
 if(found==catalog.games.end())throw std::runtime_error("Unknown demo production");
 if(operation=="demoscene-catalog-preview"){if(network && bundledPreview(*found).empty())fetchPreview(*found,state);emit(*found);return;}
 if(operation=="demoscene-catalog-cleanup"){cleanupInterrupted(system,systems.parent_path());return;}
 if(operation=="demoscene-catalog-remove"){removeInstalled(*found,system,systems.parent_path());emit(*found);return;}
 if(operation!="demoscene-catalog-install")throw std::runtime_error("Invalid demo catalog operation");
 if(!network)throw std::runtime_error("Network downloads are disabled");
 if(!installed(*found,system,systems.parent_path(),false) || arg("--overwrite")=="true"){
  requireGameStorageMount(fs::weakly_canonical(system.path),true);fs::create_directories(system.path);
  std::uint64_t previous=UINT64_MAX, previousTotal=UINT64_MAX;
  bool videoChanged=false;
  install(*found,system,systems.parent_path(),[&](auto bytes,auto total){
   const auto position=total?bytes*100/total:bytes/(1024*1024);
   if(previous!=position || previousTotal!=total){
    previous=position;previousTotal=total;
    std::cout<<"RETRORUN_PROGRESS "<<bytes<<' '<<total<<'\n'<<std::flush;
   }
   return true;
  },https_stream::get,&videoChanged);
  if(videoChanged)out.append_attribute("videoChanged")=true;
 }
 emit(*found);
}
}
