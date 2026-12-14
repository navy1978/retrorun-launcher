#include "Application.h"
#include "i18n/Messages.h"
#include "library/DemoScenePaths.h"
#include <algorithm>
#include <ctime>
#include <iostream>
#include "platform/StorageMountGuard.h"

void Application::enterDemoScene(){
 if(!demoSceneInitialized_){
  demoSceneInitialized_=demoSceneList_.initialize();demoSceneSystem_.name="demoscene";demoSceneSystem_.fullName=tr("DEMO SCENE");demoSceneSystem_.retroRun=RetroRunConfig{};
  demoSceneList_.setSectionHeadingVisible(true);
  demoSceneList_.setCollectionTitle(tr("INSTALLED DEMOS"));
  demoSceneList_.setEmptyMessage(tr("No demos found."),tr("Add demos or refresh the catalog."));
  demoSceneList_.setThemeColors(nativeTheme_.colors);demoSceneList_.setCoverStyle(settings_.coverStyle);demoSceneList_.setAnimationLevel(settings_.animationLevel);demoSceneList_.setAnimationsEnabled(settings_.uiAnimations && settings_.animationLevel==AnimationLevel::Full);
  demoSceneList_.setFavoriteResolver([this](const Game& game){return favorites_.isFavorite("demoscene",game);});
  demoSceneList_.setDetailRowsResolver([this](const Game& game){GameListView::DetailRows rows{};rows[0]={tr("Group: "),game.developer};rows[1]={tr("Year: "),game.releaseDate.substr(0,4)};if(game.path.rfind("demo-catalog:",0)==0)rows[2]={tr("Status: "),tr("Available")};for(const auto& item:demoSceneCatalog_)if(item.installed && (item.path==game.path || game.path=="demo-catalog:"+item.id))rows[2]={tr("Status: "),tr("Installed")};auto found=demoScenePlayed_.find(game.path);if(found!=demoScenePlayed_.end()){const auto stamp=static_cast<std::time_t>(found->second);std::tm local{};if(localtime_r(&stamp,&local))rows[2]={tr("Last played: "),displayDate(local,settings_.dateFormat)};}return rows;});
 }
 demoSceneBrowsingCatalog_=false;
 startDemoScene("demoscene-list");
}
void Application::openDemoSceneCatalog(){
 demoSceneBrowsingCatalog_=true;
 startDemoScene("demoscene-catalog-list");
}
void Application::startDemoScene(const std::string& operation,const std::string& value){
 const bool preview=operation=="demoscene-catalog-preview";
 serviceJob_.stop();serviceOperation_=operation;
 if(operation=="demoscene-catalog-refresh")demoScenePreviewTried_.clear();
 if(!preview){utility_=Utility::DemoScene;demoScenePage_=DemoPage::Busy;}
 if(!preview)optionsMenu_.openUtility(tr("DEMO SCENE"),{tr(operation=="demoscene-catalog-install"?"Downloading and verifying demo...":operation=="demoscene-prepare"?"Preparing demo...":"Loading demo library..."),tr("B: Cancel")},false);
 const bool catalog=operation.rfind("demoscene-catalog-",0)==0;
 demoSceneProgress_=UINT64_MAX;demoSceneProgressEvent_=0;
 std::vector<std::string> args{"--operation",operation,"--systems",systemsConfigPath_.string(),"--config",configDirectory_.string(),"--refresh",value=="refresh"?"true":"false"};
 if(operation=="demoscene-prepare"){auto* game=demoSceneList_.selectedGame();if(!game){utility_=Utility::None;optionsMenu_.close();return;}demoSceneSelection_=game->path;args.insert(args.end(),{"--rom",game->path});}
 if(operation=="demoscene-setting")args.insert(args.end(),{"--query",value});
 if((operation=="demoscene-catalog-install" || operation=="demoscene-catalog-cleanup") && !demoSceneDestination_.empty())args.insert(args.end(),{"--root",demoSceneDestination_});
 if(catalog){
  args.insert(args.end(),{"--preferences",configDirectory_.string(),"--key",value});
  if(operation=="demoscene-catalog-install")args.insert(args.end(),{"--overwrite","true"});
  auto manifest=defaultThemeDirectory().parent_path().parent_path()/"demoscene/catalog.json";
  if(!std::filesystem::is_regular_file(manifest))manifest="/usr/share/retrorun-launcher/demoscene/catalog.json";
  args.insert(args.end(),{"--manifest",manifest.string()});
 }
 if(!serviceJob_.start(catalog?systemServiceExecutable_:libraryServiceExecutable_,std::move(args),{},preview?20:catalog?1800:30,catalog && !preview,catalog && !preview)){if(preview){std::cerr<<"Demo preview: "<<serviceJob_.error()<<'\n';return;}demoScenePage_=DemoPage::Message;optionsMenu_.openUtilityText(tr("DEMO SCENE"),serviceJob_.error());}redraw_=true;
}
void Application::handleDemoSceneReply(pugi::xml_node root){
 if(navigation_.section()!=Navigation::Section::DemoScene)return;
 const bool preview=serviceOperation_=="demoscene-catalog-preview";
 if(!serviceJob_.succeeded() || *root.attribute("error").value()){
  const std::string error=*root.attribute("error").value()?root.attribute("error").value():serviceJob_.error();std::cerr<<"Demo Scene: "<<error<<'\n';if(preview)return;demoScenePage_=DemoPage::Message;utility_=Utility::DemoScene;optionsMenu_.openUtilityText(tr("DEMO SCENE"),tr(error.c_str()));if(error=="DOSBox Pure core not found.")notify(error,true);return;
 }
 if(preview){
  const auto node=root.child("game");const std::string id=node.attribute("id").value();
  auto found=std::find_if(demoSceneCatalog_.begin(),demoSceneCatalog_.end(),[&](const auto& item){return item.id==id;});
  if(found!=demoSceneCatalog_.end()){found->image=node.attribute("image").value();if(const auto* game=demoSceneList_.selectedGame();game && (game->path=="demo-catalog:"+id || (found->installed && game->path==found->path)))showDemoSceneLibrary();}return;
 }
 if(root.attribute("catalog")){
  if(serviceOperation_=="demoscene-catalog-cleanup"){startDemoScene("demoscene-catalog-list");return;}
  if(serviceOperation_=="demoscene-catalog-remove"){
   demoSceneCatalog_.erase(std::remove_if(demoSceneCatalog_.begin(),demoSceneCatalog_.end(),[&](const auto& item){return item.id==demoSceneCatalogId_;}),demoSceneCatalog_.end());
   notify("Download removed");startDemoScene("demoscene-list","refresh");return;
  }
  if(serviceOperation_=="demoscene-catalog-install"){
   demoSceneResume_=root.child("game").attribute("path").value();if(root.attribute("videoChanged").as_bool())notify(tr("Video installed. The download differs from the catalog."));else notify("Demo installed");const std::string destination=root.attribute("root").value();if(!destination.empty() && destination!=demoSceneRoot_)startDemoScene("demoscene-setting",destination);else startDemoScene("demoscene-list","refresh");return;
  }
  demoSceneCatalog_.clear();
  for(auto node:root.children("game")){DemoCatalogItem item;item.id=node.attribute("id").value();item.name=node.attribute("name").value();item.date=node.attribute("date").value();item.developer=node.attribute("developer").value();item.description=node.attribute("description").value();item.license=node.attribute("license").value();item.licenseUrl=node.attribute("licenseUrl").value();item.source=node.attribute("source").value();item.notice=node.child_value("notice");item.bytes=node.attribute("bytes").as_ullong();item.path=node.attribute("path").value();item.installed=node.attribute("installed").as_bool();item.image=node.attribute("image").value();item.video=node.attribute("video").as_bool();item.hasPreview=node.attribute("hasPreview").as_bool();demoSceneCatalog_.push_back(std::move(item));}
  showDemoSceneLibrary();utility_=Utility::None;optionsMenu_.close();return;
 }
 if(serviceOperation_=="demoscene-setting"){startDemoScene("demoscene-list","refresh");return;}
 if(serviceOperation_=="demoscene-prepare"){
  const auto* selected=demoSceneList_.selectedGame();if(!selected || selected->path!=demoSceneSelection_ || demoSceneSelection_!=root.attribute("rom").value())return;
  auto node=root.child("launch");LaunchRequest request;request.workingDirectory=node.attribute("workingDirectory").value();request.corePath=node.attribute("core").value();request.systemDirectory=node.attribute("systemDirectory").value();for(auto argument:node.children("arg"))request.arguments.push_back(argument.text().as_string());
  if(request.arguments.empty()){demoScenePage_=DemoPage::Message;optionsMenu_.openUtilityText(tr("DEMO SCENE"),tr("Invalid demo launch response"));return;}
  const Game game=*selected;utility_=Utility::None;optionsMenu_.close();launchGame(demoSceneSystem_,game,true,-1,{},&request);return;
 }
 const auto previous=demoSceneList_.selectedGame()?demoSceneList_.selectedGame()->path:std::string{};
 demoSceneRoot_=root.attribute("root").value();demoSceneSystem_.path=demoSceneRoot_;demoScenePlayed_.clear();demoSceneErrors_.clear();std::vector<Game> games;
 for(auto node:root.children("game")){Game game;game.path=node.attribute("path").value();game.name=node.attribute("name").value();game.description=node.attribute("description").value();game.developer=node.attribute("developer").value();game.releaseDate=node.attribute("date").value();game.image=node.attribute("image").value();game.video=node.attribute("video").value();game.favorite=node.attribute("favorite").as_bool();game.systemId="dos";game.systemTitle=tr("DEMO SCENE");game.logicalRoot=demoSceneRoot_;game.relativePath=node.attribute("relative").value();game.artworkOrigin=game.image.empty()?ArtworkOrigin::Absent:ArtworkOrigin::Original;if(node.attribute("played"))demoScenePlayed_[game.path]=node.attribute("played").as_ullong();if(*node.attribute("error").value())demoSceneErrors_[game.path]=node.attribute("error").value();games.push_back(std::move(game));}
 demoSceneLocalGames_=std::move(games);showDemoSceneLibrary();if(!demoSceneResume_.empty()){demoSceneList_.selectGame(demoSceneResume_);demoSceneResume_.clear();}else if(!previous.empty())demoSceneList_.selectGame(previous);demoSceneLoaded_=true;utility_=Utility::None;optionsMenu_.close();startDemoScene("demoscene-catalog-list");redraw_=true;
}
void Application::showDemoSceneOptions(){
 utility_=Utility::DemoScene;demoScenePage_=DemoPage::Options;const auto* game=demoSceneBrowsingCatalog_?nullptr:demoSceneList_.selectedGame();std::vector<std::string> rows;if(game){rows.push_back(tr(favorites_.isFavorite("demoscene",*game)?"Remove from favorites":"Add to favorites"));rows.push_back(tr("Production information"));}rows.push_back(tr(demoSceneBrowsingCatalog_?"Installed demos":"Open catalog"));rows.push_back(tr("Refresh library"));rows.push_back(tr("Demo library path"));rows.push_back(tr("Refresh demo catalog"));rows.push_back(tr("Add your own demos"));optionsMenu_.openUtility(tr("DEMO SCENE"),std::move(rows));if(demoSceneBrowsingCatalog_)optionsMenu_.setUtilityFullScreen();
}
bool Application::handleDemoSceneKey(SDL_Keycode key){
 if(navigation_.section()!=Navigation::Section::DemoScene)return false;
 if(demoSceneBrowsingCatalog_ && (key==SDLK_LEFT || key==SDLK_RIGHT))return true;
 if(key==SDLK_UP)demoSceneList_.previous();else if(key==SDLK_DOWN)demoSceneList_.next();
 else if(key==SDLK_PAGEUP || key==SDLK_PAGEDOWN){int width,height;SDL_GetRendererOutputSize(renderer_,&width,&height);demoSceneList_.page(key==SDLK_PAGEUP?-1:1,height);}
 else if(key==SDLK_RETURN || key==SDLK_SPACE){if(const auto* game=demoSceneList_.selectedGame()){if(demo_scene::videoContent(game->path)){const auto path=game->path,title=game->name;utility_=Utility::None;optionsMenu_.close();playMedia(path,title,true);}else if(game->path.rfind("demo-catalog:",0)==0){demoSceneCatalogId_=game->path.substr(13);showDemoSceneDownload();}else startDemoScene("demoscene-prepare");}else if(!demoSceneBrowsingCatalog_)openDemoSceneCatalog();else showDemoSceneOptions();}
 else if(key==SDLK_ESCAPE || key==SDLK_BACKSPACE){serviceJob_.stop();if(demoSceneBrowsingCatalog_){demoSceneBrowsingCatalog_=false;showDemoSceneLibrary();return true;}demoSceneList_.cancelAnimations();navigation_.select(Navigation::Section::Extra);shellView_.setExtraMode(true);shellView_.selectTool(11);}
 else if(key==SDLK_f || key==SDLK_y)showDemoSceneOptions();else return false;redraw_=true;return true;
}
bool Application::handleDemoSceneUtility(OptionsMenu::Request request){
 if(utility_!=Utility::DemoScene)return false;using R=OptionsMenu::Request;
 if(request==R::UtilityBack){if(demoScenePage_==DemoPage::DestinationError){showDemoSceneDestinations();return true;}if(demoScenePage_==DemoPage::Destination){showDemoSceneDownload();return true;}if(demoScenePage_==DemoPage::Busy){const bool installing=serviceOperation_=="demoscene-catalog-install";serviceJob_.stop();if(installing){startDemoScene("demoscene-catalog-cleanup",demoSceneCatalogId_);return true;}}utility_=Utility::None;optionsMenu_.close();
 if(!demoSceneLoaded_){navigation_.select(Navigation::Section::Extra);shellView_.setExtraMode(true);shellView_.selectTool(11);}
 return true;}
 if(request!=R::UtilitySelect)return true;
 if(demoScenePage_==DemoPage::Destination){
  const auto index=optionsMenu_.utilitySelection();if(index<0 || std::size_t(index)>=demoSceneDestinations_.size())return true;
  const auto& target=demoSceneDestinations_[index];
  try{if(target.readOnly)throw std::runtime_error("This card is mounted read-only. Choose a writable destination.");requireGameStorageMount(std::filesystem::weakly_canonical(target.path),true);}
  catch(const std::exception& error){demoScenePage_=DemoPage::DestinationError;optionsMenu_.openUtilityText(target.label,tr(error.what()));return true;}
  demoSceneDestination_=target.path.string();demoSceneDestinationLabel_=target.label+" / "+target.path.filename().string();startDemoScene("demoscene-catalog-install",demoSceneCatalogId_);return true;
 }
 if(demoScenePage_==DemoPage::Remove){
  if(optionsMenu_.utilitySelection()==0)startDemoScene("demoscene-catalog-remove",demoSceneCatalogId_);
  else showDemoSceneDownload();
  return true;
 }
 if(demoScenePage_==DemoPage::Download){
  auto found=std::find_if(demoSceneCatalog_.begin(),demoSceneCatalog_.end(),[&](const auto& item){return item.id==demoSceneCatalogId_;});
  if(found==demoSceneCatalog_.end())return true;
  int index=optionsMenu_.utilitySelection();
  if(index==0){showDemoSceneDestinations();return true;}
  if(found->installed && index==1){
   demoScenePage_=DemoPage::Remove;
   optionsMenu_.openUtility(tr("REMOVE DOWNLOAD?"),{tr("Remove downloaded files"),tr("Cancel")});
   optionsMenu_.setUtilityFullScreen();optionsMenu_.setUtilitySelection(1);
   return true;
  }
  demoScenePage_=DemoPage::Message;
  optionsMenu_.openUtilityText(found->name,index==(found->installed?2:1)?found->description:found->license+"\n"+found->licenseUrl+"\n\n"+found->source+"\n\n"+found->notice);
  optionsMenu_.setUtilityFullScreen();
  return true;
 }
 if(demoScenePage_!=DemoPage::Options)return true;
 const auto* game=demoSceneBrowsingCatalog_?nullptr:demoSceneList_.selectedGame();int index=optionsMenu_.utilitySelection();
 if(game && index==0){try{favorites_.toggle("demoscene",*game);demoSceneList_.languageChanged();favoritesDirty_=true;notify("Favorites updated");}catch(const std::exception& e){notify(e.what(),true);}showDemoSceneOptions();}
 else if(game && index==1){demoScenePage_=DemoPage::Message;std::string info=game->name+"\n"+game->developer+"\n"+game->releaseDate+"\n\n"+game->description;auto error=demoSceneErrors_.find(game->path);if(error!=demoSceneErrors_.end())info+="\n\n"+error->second;optionsMenu_.openUtilityText(tr("DEMO SCENE"),info);}
 else {if(game)index-=2;if(index==0){if(demoSceneBrowsingCatalog_){demoSceneBrowsingCatalog_=false;showDemoSceneLibrary();utility_=Utility::None;optionsMenu_.close();}else openDemoSceneCatalog();}else if(index==1)startDemoScene("demoscene-list","refresh");else if(index==2){textPurpose_=TextPurpose::DemoScenePath;textEntry_.open(tr("DEMO LIBRARY PATH"),demoSceneRoot_);}else if(index==3){demoSceneBrowsingCatalog_=true;startDemoScene("demoscene-catalog-refresh");}else{demoScenePage_=DemoPage::Message;optionsMenu_.openUtilityText(tr("ADD YOUR OWN DEMOS"),std::string(tr("Copy each demo or video into its own folder here:"))+"\n\n"+demoSceneRoot_+"\n\n"+tr("Keep the executable and data files together, then select Refresh library. Use demo.xml to choose startup when a folder contains several executables."));}}
 redraw_=true;return true;
}
void Application::showDemoSceneLibrary(){
 const auto previous=demoSceneList_.selectedGame()?demoSceneList_.selectedGame()->path:std::string{};
 demoSceneList_.setCollectionTitle(tr(demoSceneBrowsingCatalog_?"DEMO SCENE CATALOG":"INSTALLED DEMOS"));
 demoSceneList_.setEmptyMessage(tr(demoSceneBrowsingCatalog_?"No demos found.":"No demos installed."),
                                tr(demoSceneBrowsingCatalog_?"Refresh the catalog or change filters.":"Press A to open the catalog."));
 auto games=demoSceneBrowsingCatalog_?std::vector<Game>{}:demoSceneLocalGames_;for(auto& game:games){if(!demo_scene::videoContent(game.path))game.name+=" (DOS)";
  if(game.image.empty())for(const auto& item:demoSceneCatalog_)if(item.installed && item.path==game.path && !item.image.empty()){game.image=item.image;game.artworkOrigin=ArtworkOrigin::Original;break;}
 }
 for(const auto& item:demoSceneCatalog_){
  if(!demoSceneBrowsingCatalog_ && !item.installed)continue;
  if(item.installed && std::any_of(games.begin(),games.end(),[&](const auto& game){return game.path==item.path;}))continue;
  Game game;game.path=demoSceneBrowsingCatalog_?"demo-catalog:"+item.id:item.path;game.name=item.name;game.developer=item.developer;game.releaseDate=item.date;game.description=item.description;game.systemId="dos";game.systemTitle=tr("DEMO SCENE");game.logicalRoot=demoSceneRoot_;game.relativePath=item.id;game.image=item.image;game.artworkOrigin=game.image.empty()?ArtworkOrigin::Absent:ArtworkOrigin::Original;games.push_back(std::move(game));
 }
 demoSceneList_.setContent(&demoSceneSystem_,std::move(games));
 if(!demoSceneResume_.empty()){demoSceneList_.selectGame(demoSceneResume_);demoSceneResume_.clear();}else if(!previous.empty())demoSceneList_.selectGame(previous);
 redraw_=true;
}
void Application::showDemoSceneDownload(){
 auto found=std::find_if(demoSceneCatalog_.begin(),demoSceneCatalog_.end(),[&](const auto& item){return item.id==demoSceneCatalogId_;});if(found==demoSceneCatalog_.end())return;
 utility_=Utility::DemoScene;demoScenePage_=DemoPage::Download;
 std::vector<std::string> rows{tr(found->installed?(found->video?"Download video again":"Reinstall demo"):(found->video?"Download video":"Download demo"))};
 if(found->installed)rows.push_back(tr("Remove download"));
 rows.push_back(tr("Description"));rows.push_back(tr("License and source"));
 optionsMenu_.openUtility(found->name,std::move(rows));optionsMenu_.setUtilityFullScreen();
 std::vector<std::string> values;values.push_back(std::to_string((found->bytes+1023)/1024)+" KiB");optionsMenu_.setUtilityValues(std::move(values),{});
}
void Application::showDemoSceneDestinations(){
 utility_=Utility::DemoScene;demoScenePage_=DemoPage::Destination;demoSceneDestinations_.clear();
 const auto live=GameStorages::discover();
 for(const auto& card:live)if(card.id=="sd1" || std::any_of(gameStorages_.begin(),gameStorages_.end(),[&](const auto& known){return known.id==card.id && known.root==card.root;}))
  demoSceneDestinations_.push_back({tr(card.label.c_str()),card.root/"demoscene",card.readOnly});
 if(demoSceneDestinations_.empty())demoSceneDestinations_.push_back({tr("Configured folder"),demoSceneRoot_,false});
 else if(!demoSceneRoot_.empty() && std::none_of(demoSceneDestinations_.begin(),demoSceneDestinations_.end(),[&](const auto& item){return item.path==demoSceneRoot_;})){
  const bool onCard=std::any_of(live.begin(),live.end(),[&](const auto& card){const auto relative=std::filesystem::path(demoSceneRoot_).lexically_relative(card.root);return !relative.empty() && *relative.begin()!="..";});
  if(!onCard)demoSceneDestinations_.push_back({tr("Configured folder"),demoSceneRoot_,false});
 }
 std::vector<std::string> rows,values;int selected=-1;
 for(const auto& item:demoSceneDestinations_){
  rows.push_back(item.label+(item.readOnly?std::string(" · ")+tr("Read-only"):" / "+item.path.filename().string()));
  std::error_code ec;auto existing=item.path;while(!existing.empty() && !std::filesystem::exists(existing,ec))existing=existing.parent_path();
  const auto space=std::filesystem::space(existing,ec);values.push_back(ec?tr("Unavailable"):std::to_string(space.available/(1024*1024))+" MiB "+tr("free"));
  if(selected<0 && !item.readOnly)selected=int(rows.size()-1);
 }
 optionsMenu_.openUtility(tr("SAVE DOWNLOAD TO"),std::move(rows));optionsMenu_.setUtilityValues(std::move(values),{});if(selected>=0)optionsMenu_.setUtilitySelection(selected);
}
void Application::updateDemoScene(){
 if(navigation_.section()==Navigation::Section::DemoScene && !optionsMenu_.isOpen() && !serviceJob_.running()){
  const auto* game=demoSceneList_.selectedGame();auto found=std::find_if(demoSceneCatalog_.begin(),demoSceneCatalog_.end(),[&](const auto& item){return game && (game->path=="demo-catalog:"+item.id || (item.installed && game->path==item.path));});
  const std::string id=found==demoSceneCatalog_.end()?"":found->id;const auto now=SDL_GetTicks();
  if(id!=demoScenePreviewSelection_){demoScenePreviewSelection_=id;demoScenePreviewAt_=now;}
  else if(found!=demoSceneCatalog_.end() && found->hasPreview && found->image.empty() && now-demoScenePreviewAt_>=200 && demoScenePreviewTried_.insert(id).second){demoScenePreviewId_=id;startDemoScene("demoscene-catalog-preview",id);}
 }

 if(navigation_.section()!=Navigation::Section::DemoScene || demoScenePage_!=DemoPage::Busy || !serviceJob_.running() || serviceOperation_!="demoscene-catalog-install")return;
 const auto bytes=serviceJob_.transferred();const auto event=serviceJob_.eventRevision();if(bytes==demoSceneProgress_ && event==demoSceneProgressEvent_)return;
 demoSceneProgress_=bytes;demoSceneProgressEvent_=event;const auto total=serviceJob_.transferTotal();std::string phase=tr("Downloading and verifying demo...");pugi::xml_document message;if(message.load_string(serviceJob_.event().c_str()))phase=tr(message.child("event").attribute("label").value());
 optionsMenu_.setUtilityRows({phase,demoSceneDestinationLabel_,total?std::to_string(bytes*100/total)+"%":tr("Downloading..."),(total?std::to_string(bytes)+" / "+std::to_string(total):std::to_string(bytes))+" "+tr("bytes"),tr("B: Cancel")});optionsMenu_.setUtilityProgress(total?float(bytes)/total:-1);redraw_=true;
}
