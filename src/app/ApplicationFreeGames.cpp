#include "Application.h"
#include "ui/FileSize.h"
#include "i18n/Messages.h"
#include <algorithm>
#include <iostream>

void Application::enterFreeGames(){
 if(!freeGamesInitialized_){
  freeGamesInitialized_=freeGamesList_.initialize();freeGamesSystem_.name="free-games";freeGamesSystem_.fullName=tr("FREE GAMES");freeGamesList_.setCollectionMode();freeGamesList_.setThemeColors(nativeTheme_.colors);freeGamesList_.setCoverStyle(settings_.coverStyle);freeGamesList_.setAnimationLevel(settings_.animationLevel);freeGamesList_.setAnimationsEnabled(settings_.uiAnimations && settings_.animationLevel==AnimationLevel::Full);
  freeGamesList_.setSectionHeadingVisible(true);
  freeGamesList_.setCollectionTitle(tr("INSTALLED GAMES"));
  freeGamesList_.setEmptyMessage(tr("Loading catalog..."),tr("Please wait..."));
  freeGamesList_.setDetailRowsResolver([this](const Game& game){GameListView::DetailRows rows{};auto found=std::find_if(freeGames_.begin(),freeGames_.end(),[&](const auto& e){return e.id==game.relativePath;});if(found!=freeGames_.end()){rows={{{std::string(tr("System"))+": ",found->systemName},{std::string(tr("License"))+": ",found->license},{std::string(tr("Status"))+": ",tr(found->update?"Update available":found->installed?"Installed":"Available")}}};}return rows;});
 }
 freeGamesBrowsingCatalog_=false;
 freeGamesOffset_=0;freeGamesQuery_.clear();freeGamesFilter_.clear();
 startFreeGames("freegames-list",false);
}
void Application::openFreeGamesCatalog(){
 freeGamesBrowsingCatalog_=true;
 freeGamesOffset_=0;freeGamesQuery_.clear();freeGamesFilter_.clear();
 startFreeGames("freegames-catalog");
}
void Application::startFreeGames(const std::string& operation,bool busy,const std::string& key,const std::string& value){
 if(serviceJob_.running())serviceJob_.stop();serviceOperation_=operation;freeGamesBusy_=busy;freeGamesLastProgress_=UINT64_MAX;freeGamesEvent_=0;freeGamesPhase_=tr(operation=="freegames-install"?"Downloading and verifying game...":"Loading catalog...");
 std::vector<std::string> args{"--operation",operation,"--preferences",configDirectory_.string(),"--systems",systemsConfigPath_.string(),"--offset",std::to_string(freeGamesOffset_),"--query",freeGamesQuery_,"--system",freeGamesFilter_,"--key",key.empty()?freeGamesSelected_:key,"--scope",freeGamesBrowsingCatalog_?"catalog":"library"};
 if(!value.empty())args.insert(args.end(),{"--value",value});if(freeGamesReinstall_)args.insert(args.end(),{"--overwrite","true"});
 std::filesystem::path catalog=defaultThemeDirectory().parent_path().parent_path()/"freegames/catalog.json";if(!std::filesystem::is_regular_file(catalog))catalog="/usr/share/retrorun-launcher/freegames/catalog.json";args.insert(args.end(),{"--manifest",catalog.string()});
 if(busy){utility_=Utility::FreeGames;freeGamesPage_=FreeGamesPage::Busy;optionsMenu_.openUtility(tr("FREE GAMES"),{tr(operation=="freegames-install"?"Downloading and verifying game...":"Loading catalog..."),tr("B: Cancel")},false);}
 if(!serviceJob_.start(systemServiceExecutable_,std::move(args),{},1800,true,true)){freeGamesBusy_=false;utility_=Utility::FreeGames;freeGamesPage_=FreeGamesPage::Result;optionsMenu_.openUtilityText(tr("FREE GAMES"),serviceJob_.error());}redraw_=true;
}
void Application::showFreeGames(){
 std::vector<Game> games;for(const auto& e:freeGames_){Game game;game.name=e.title;game.path="freegames:"+e.id;game.systemId=e.system;game.systemTitle=e.systemName;game.relativePath=e.id;game.logicalRoot="free-games-catalog";game.description=e.description;game.image=e.image;games.push_back(std::move(game));}
 const auto selected=freeGamesList_.selectedGame()?freeGamesList_.selectedGame()->path:std::string{};freeGamesSystem_.fullName=tr("FREE GAMES")+std::string(" — ")+(freeGamesFilter_.empty()?tr("ALL"):freeGamesFilter_)+"  "+std::to_string(freeGames_.empty()?0:freeGamesOffset_+1)+"–"+std::to_string(freeGamesOffset_+freeGames_.size())+" / "+std::to_string(freeGamesTotal_);
 freeGamesList_.setCollectionTitle(freeGamesBrowsingCatalog_?tr("FREE GAMES CATALOG"):tr("INSTALLED GAMES"));
 if(freeGamesBrowsingCatalog_)freeGamesList_.setEmptyMessage(tr("No free games found."),tr("Refresh the catalog or change filters."));
 else freeGamesList_.setEmptyMessage(tr("No free games installed."),tr("Press A to open the catalog."));
 freeGamesList_.setContent(&freeGamesSystem_,std::move(games));if(!selected.empty())freeGamesList_.selectGame(selected);if(!freeGamesRestorePath_.empty()){for(const auto& item:freeGames_)if(item.path==freeGamesRestorePath_){freeGamesList_.selectGame("freegames:"+item.id);break;}freeGamesRestorePath_.clear();}freeGamesLoaded_=true;freeGamesPreviewId_.clear();redraw_=true;
}
void Application::handleFreeGamesReply(pugi::xml_node root){
 const bool preview=serviceOperation_=="freegames-preview";freeGamesBusy_=false;
 if(root.attribute("enabled"))freeGamesEnabled_=root.attribute("enabled").as_bool(true);if(root.attribute("network"))freeGamesOnline_=root.attribute("network").as_bool(true);if(root.attribute("url"))freeGamesUrl_=root.attribute("url").value();
 if(!serviceJob_.succeeded() || *root.attribute("error").value()){
  const std::string error=*root.attribute("error").value()?root.attribute("error").value():serviceJob_.error();std::cerr<<"Free Games "<<serviceOperation_<<": "<<error<<'\n';if(preview || serviceOperation_=="freegames-cleanup")return;
  utility_=Utility::FreeGames;freeGamesPage_=FreeGamesPage::Result;optionsMenu_.openUtilityText(tr("FREE GAMES"),error);return;
 }
 auto parse=[](pugi::xml_node n){FreeGameItem e;e.id=n.attribute("id").value();e.title=n.attribute("title").value();e.system=n.attribute("system").value();e.systemName=n.attribute("systemName").value();e.description=n.attribute("description").value();e.genre=n.attribute("genre").value();e.developer=n.attribute("developer").value();e.license=n.attribute("license").value();e.licenseUrl=n.attribute("licenseUrl").value();e.source=n.attribute("source").value();e.path=n.attribute("path").value();e.image=n.attribute("image").value();e.version=n.attribute("version").value();e.installed=n.attribute("installed").as_bool();e.update=n.attribute("update").as_bool();e.bytes=n.attribute("bytes").as_ullong();e.notice=n.child("notice").text().as_string();return e;};
 freeGamesOnline_=root.attribute("network").as_bool(true);freeGamesEnabled_=root.attribute("enabled").as_bool(true);freeGamesUrl_=root.attribute("url").value();
 if(serviceOperation_=="freegames-list" || serviceOperation_=="freegames-refresh" || serviceOperation_=="freegames-catalog"){
  freeGames_.clear();freeGamesSystems_.clear();for(auto node:root.children("game"))freeGames_.push_back(parse(node));for(auto node:root.children("system"))freeGamesSystems_.emplace_back(node.attribute("id").value(),node.attribute("name").value());freeGamesTotal_=root.attribute("total").as_uint();showFreeGames();utility_=Utility::None;optionsMenu_.close();return;
 }
 if(serviceOperation_=="freegames-remove"){notify("Download removed");startFreeGames("freegames-list",false);return;}
 if(serviceOperation_=="freegames-setting"){startFreeGames("freegames-list");return;}
 if(auto node=root.child("game")){
  auto item=parse(node);auto found=std::find_if(freeGames_.begin(),freeGames_.end(),[&](const auto& e){return e.id==item.id;});if(found!=freeGames_.end())*found=item;
  if(preview){if(freeGamesList_.selectedGame() && freeGamesList_.selectedGame()->relativePath==item.id){const auto selected=item.id;showFreeGames();freeGamesPreviewId_=selected;}return;}
  freeGamesSelected_=item.id;
  if(serviceOperation_=="freegames-install"){
   freeGamesReinstall_=false;showFreeGames();notify("Game installed");
  }
  freeGamesPage_=FreeGamesPage::Details;utility_=Utility::FreeGames;
  std::vector<std::string> rows{tr(item.installed?(item.update?"Install update":"Reinstall game"):"Download game")};if(item.installed)rows.push_back(tr("Remove download"));rows.push_back(tr("Description"));rows.push_back(tr("License and source"));
  optionsMenu_.openUtility(item.title,std::move(rows));optionsMenu_.setUtilityFullScreen();optionsMenu_.setUtilityValues({formatFileSize(item.bytes)},{});return;
 }
}
void Application::openFreeGamesOptions(){
 utility_=Utility::FreeGames;freeGamesPage_=FreeGamesPage::Options;std::vector<std::string> rows{tr(freeGamesBrowsingCatalog_?"Installed games":"Open catalog"),tr("Filter by system"),tr("Search"),tr("Refresh catalog"),tr("Settings")};if(freeGamesOffset_+freeGames_.size()<freeGamesTotal_)rows.push_back(tr("Next page"));if(freeGamesOffset_)rows.push_back(tr("Previous page"));optionsMenu_.openUtility(tr("FREE GAMES"),std::move(rows));if(freeGamesBrowsingCatalog_)optionsMenu_.setUtilityFullScreen();
}
bool Application::handleFreeGamesKey(SDL_Keycode key){
 if(navigation_.section()!=Navigation::Section::FreeGames)return false;
 if(freeGamesBrowsingCatalog_ && (key==SDLK_LEFT || key==SDLK_RIGHT))return true;
 if(key==SDLK_UP)freeGamesList_.previous();else if(key==SDLK_DOWN)freeGamesList_.next();
 else if(key==SDLK_RETURN || key==SDLK_SPACE){
  if(const auto* game=freeGamesList_.selectedGame()){
   if(freeGamesBrowsingCatalog_){freeGamesSelected_=game->relativePath;startFreeGames("freegames-details");}
   else{
    const auto item=std::find_if(freeGames_.begin(),freeGames_.end(),[&](const auto& entry){return entry.id==game->relativePath && entry.installed;});
    if(item!=freeGames_.end()){
     const auto system=std::find_if(configuredSystems_.begin(),configuredSystems_.end(),[&](const auto& entry){return entry.name==item->system;});
     if(system!=configuredSystems_.end()){Game local;local.path=item->path;local.name=item->title;local.systemId=item->system;launchGame(*system,local);}
    }
   }
  }else if(!freeGamesBrowsingCatalog_)openFreeGamesCatalog();else openFreeGamesOptions();
 }
 else if(key==SDLK_f)openFreeGamesOptions();
 else if(key==SDLK_ESCAPE || key==SDLK_BACKSPACE){
  if(serviceJob_.running())serviceJob_.stop();
  if(freeGamesBrowsingCatalog_){enterFreeGames();return true;}
  freeGamesList_.cancelAnimations();navigation_.select(Navigation::Section::Extra);shellView_.setExtraMode(true);shellView_.selectTool(10);
 }
 else if(key==SDLK_y){textPurpose_=TextPurpose::FreeGamesSearch;textEntry_.open(tr("SEARCH FREE GAMES"),freeGamesQuery_);}
 else if(key==SDLK_PAGEUP || key==SDLK_PAGEDOWN){if(key==SDLK_PAGEDOWN && freeGamesOffset_+50<freeGamesTotal_)freeGamesOffset_+=50;else if(key==SDLK_PAGEUP && freeGamesOffset_>=50)freeGamesOffset_-=50;startFreeGames("freegames-list");}
 else return false;redraw_=true;return true;
}
bool Application::handleFreeGamesUtility(OptionsMenu::Request request){
 if(utility_!=Utility::FreeGames)return false;using R=OptionsMenu::Request;const auto selected=optionsMenu_.utilitySelection();
 if(request==R::UtilityBack){if(freeGamesPage_==FreeGamesPage::Busy){serviceJob_.stop();freeGamesBusy_=false;freeGamesReinstall_=false;notify("Download cancelled");startFreeGames("freegames-cleanup",false);}utility_=Utility::None;optionsMenu_.close();
 if(!freeGamesLoaded_){navigation_.select(Navigation::Section::Extra);shellView_.setExtraMode(true);shellView_.selectTool(10);}
 return true;}
 if(request!=R::UtilitySelect)return true;
 if(freeGamesPage_==FreeGamesPage::Options){
  if(selected==0){if(freeGamesBrowsingCatalog_){optionsMenu_.close();enterFreeGames();}else openFreeGamesCatalog();}
  else if(selected==1){freeGamesPage_=FreeGamesPage::Filter;std::vector<std::string> rows{tr("ALL")};for(const auto& s:freeGamesSystems_)rows.push_back(s.second);optionsMenu_.openUtility(tr("FILTER BY SYSTEM"),std::move(rows));}
  else if(selected==2){textPurpose_=TextPurpose::FreeGamesSearch;textEntry_.open(tr("SEARCH FREE GAMES"),freeGamesQuery_);}
  else if(selected==3){freeGamesBrowsingCatalog_=true;freeGamesOffset_=0;startFreeGames("freegames-refresh");}
  else if(selected==4){freeGamesPage_=FreeGamesPage::Settings;optionsMenu_.openUtility(tr("FREE GAMES SETTINGS"),{tr("Online catalog"),tr("Catalog URL"),tr("Allow network downloads")});optionsMenu_.setUtilityValues({tr(freeGamesEnabled_?"On":"Off"),freeGamesUrl_.empty()?tr("Not configured"):freeGamesUrl_,tr(freeGamesOnline_?"On":"Off")},{});}
  else{const bool next=freeGamesOffset_+freeGames_.size()<freeGamesTotal_ && selected==5;if(next)freeGamesOffset_+=50;else freeGamesOffset_=freeGamesOffset_>=50?freeGamesOffset_-50:0;startFreeGames("freegames-list");}
 }else if(freeGamesPage_==FreeGamesPage::Filter){freeGamesFilter_=selected==0?"":freeGamesSystems_.at(selected-1).first;freeGamesOffset_=0;startFreeGames("freegames-list");}
 else if(freeGamesPage_==FreeGamesPage::Settings){if(selected==1){textPurpose_=TextPurpose::FreeGamesUrl;textEntry_.open(tr("HTTPS CATALOG URL"),freeGamesUrl_);}else{const auto key=selected==0?"freeGamesEnabled":"freeGamesNetwork";const bool value=selected==0?freeGamesEnabled_:freeGamesOnline_;startFreeGames("freegames-setting",true,key,value?"false":"true");}}
 else if(freeGamesPage_==FreeGamesPage::Confirm){if(selected==0){freeGamesReinstall_=true;startFreeGames("freegames-install");}else{utility_=Utility::None;optionsMenu_.close();}}
 else if(freeGamesPage_==FreeGamesPage::Remove){
  if(selected==0)startFreeGames("freegames-remove");else startFreeGames("freegames-details");
 }
 else if(freeGamesPage_==FreeGamesPage::Details){
  auto found=std::find_if(freeGames_.begin(),freeGames_.end(),[&](const auto& e){return e.id==freeGamesSelected_;});if(found==freeGames_.end())return true;
  if(selected==0){if(found->installed){freeGamesPage_=FreeGamesPage::Confirm;optionsMenu_.openUtility(tr("INSTALL A NEW COPY?"),{tr("Confirm"),tr("Cancel")});optionsMenu_.setUtilitySelection(1);}else startFreeGames("freegames-install");}
  else if(found->installed && selected==1){
   freeGamesPage_=FreeGamesPage::Remove;
   optionsMenu_.openUtility(tr("REMOVE DOWNLOAD?"),{tr("Remove downloaded files"),tr("Cancel")});
   optionsMenu_.setUtilityFullScreen();optionsMenu_.setUtilitySelection(1);
  }
  else if(selected==(found->installed?2:1)){freeGamesPage_=FreeGamesPage::Result;optionsMenu_.openUtilityText(found->title,found->description+"\n\n"+found->developer+"\n"+found->genre);}
  else{freeGamesPage_=FreeGamesPage::Result;optionsMenu_.openUtilityText(tr("LICENSE AND SOURCE"),found->license+"\n"+found->licenseUrl+"\n\n"+found->source+"\n\n"+found->notice);}
 }
 redraw_=true;return true;
}
void Application::updateFreeGames(Uint32 now){
 if(freeGamesBusy_ && serviceJob_.running()){
  const auto progress=serviceJob_.transferred();if(progress!=freeGamesLastProgress_ || freeGamesEvent_!=serviceJob_.eventRevision()){freeGamesLastProgress_=progress;if(freeGamesEvent_!=serviceJob_.eventRevision()){freeGamesEvent_=serviceJob_.eventRevision();pugi::xml_document event;if(event.load_string(serviceJob_.event().c_str()))freeGamesPhase_=tr(event.child("event").attribute("label").value());}const auto total=serviceJob_.transferTotal();optionsMenu_.setUtilityRows({freeGamesPhase_,total?std::to_string(progress*100/total)+"%":tr("Downloading..."),formatFileSize(progress)+(total?" / "+formatFileSize(total):""),tr("B: Cancel")});optionsMenu_.setUtilityProgress(total?float(progress)/total:-1);redraw_=true;}
 }
 if(!freeGamesOnline_ || !freeGamesEnabled_)return;
 if(navigation_.section()!=Navigation::Section::FreeGames || optionsMenu_.isOpen() || serviceJob_.running())return;
 const auto* game=freeGamesList_.selectedGame();if(!game || !game->image.empty())return;if(freeGamesSelection_!=game->relativePath){freeGamesSelection_=game->relativePath;freeGamesSelectionAt_=now;return;}
 if(now-freeGamesSelectionAt_>=200 && freeGamesPreviewId_!=game->relativePath){freeGamesPreviewId_=game->relativePath;freeGamesSelected_=game->relativePath;startFreeGames("freegames-preview",false);}
}
