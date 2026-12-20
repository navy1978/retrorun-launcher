#include "model/DeviceControls.h"
#include "Application.h"
#include "ui/FileSize.h"
#include "i18n/Messages.h"
#include "platform/DeviceStatus.h"
#include <SDL_syswm.h>
#ifdef None
#undef None
#endif
#include <algorithm>
#include <iostream>
#include <cstdlib>
#ifdef __linux__
#include <sys/ioctl.h>
#endif
namespace {
constexpr int pageSize=25;
std::string mediaLabel(std::string text){if(text.size()>180){std::size_t n=177;while(n && (static_cast<unsigned char>(text[n])&0xc0)==0x80)--n;text=text.substr(0,n)+"...";}return text;}
}
void Application::openMedia(){prepareStorageRoots();if(storageRoots_.empty()){notify("Game storage unavailable",true);return;}mediaListingRoots_=storageRoots_;mediaCacheRoot_=storageRoots_.front().path;mediaRoot_=mediaCacheRoot_;mediaPage_=MediaPage::Home;mediaSourceSelection_=0;mediaListing_=false;startMedia("media-list");}
void Application::startMedia(const std::string& operation,const std::string& source){
 if(operation=="media-list"&&!mediaListing_){
  if(mediaListingRoots_.empty())mediaListingRoots_.push_back({mediaRoot_,"",true});
  mediaListing_=true;mediaListingRoot_=0;mediaRoot_=mediaListingRoots_.front().path;
  mediaSources_.clear();mediaImports_.clear();mediaImportRoots_.clear();mediaDirectory_.clear();
 }
 if(operation!="media-list" && operation!="media-open"){if(mediaEpgJob_.running())mediaEpgAttempt_=0;mediaEpgJob_.stop();}serviceJob_.stop();mediaReturn_=mediaPage_;mediaPage_=MediaPage::Busy;utility_=Utility::Media;serviceOperation_=operation;mediaProgress_=UINT64_MAX;
 optionsMenu_.openUtility(tr("MEDIA"),{tr("Please wait...")},false);
 std::vector<std::string> args{"--operation",operation,"--preferences",(configDirectory_/"launcher.xml").string(),"--root",mediaRoot_.string()};
 if(!mediaCacheRoot_.empty())args.insert(args.end(),{"--cache-root",mediaCacheRoot_.string()});
 if(!gameStorages_.empty())args.insert(args.end(),{"--per-card","true","--legacy-catalog",mediaRoot_==mediaCacheRoot_?"true":"false"});
 if(!mediaId_.empty())args.insert(args.end(),{"--identifier",mediaId_});
 if(operation=="media-rename")args.insert(args.end(),{"--value",source});
 if(operation=="media-import" && optionsMenu_.utilitySelection()>=0)args.insert(args.end(),{"--filename",source});
 if(!serviceJob_.start(systemServiceExecutable_,std::move(args),operation=="media-add"?source:"",365,false,true)){mediaPage_=MediaPage::Message;optionsMenu_.openUtility(tr("MEDIA"),{tr("Media service unavailable")},false);}
}
void Application::updateMediaProgress(){
 if(utility_!=Utility::Media || mediaPage_!=MediaPage::Busy || !serviceJob_.running())return;
 const auto bytes=serviceJob_.transferred(),total=serviceJob_.transferTotal();if(!bytes || bytes==mediaProgress_)return;mediaProgress_=bytes;
 std::string value=formatFileSize(bytes);if(total)value+=" / "+formatFileSize(total)+" · "+std::to_string(bytes*100/total)+"%";
 optionsMenu_.openUtility(tr("MEDIA"),{tr(total && bytes==total?"Preparing playlist...":"Downloading playlist..."),value,tr("B: Cancel")},false);redraw_=true;
}
void Application::handleMediaReply(pugi::xml_node root){
 if(!serviceJob_.succeeded() || *root.attribute("error").value()){
  mediaListing_=false;mediaOpenImported_=false;
  mediaPage_=MediaPage::Message;optionsMenu_.openUtilityText(tr("MEDIA"),tr(*root.attribute("error").value()?root.attribute("error").value():"Unable to load playlist"));return;
 }
 if(serviceOperation_=="media-list"){
  const auto& current=mediaListingRoots_[mediaListingRoot_];
  if(!mediaDirectory_.empty())mediaDirectory_+=" | ";mediaDirectory_+=current.name+": "+root.attribute("directory").as_string();
  for(auto p:root.children("playlist")){
   const std::string origin=p.attribute("storage").value();
   auto card=std::find_if(mediaListingRoots_.begin(),mediaListingRoots_.end(),[&](const auto& value){return value.path==(origin.empty()?current.path:std::filesystem::path(origin));});
   if(!origin.empty()&&card==mediaListingRoots_.end())continue;
   if(card==mediaListingRoots_.end())card=mediaListingRoots_.begin();
   const std::string identifier=p.attribute("id").value();
   if(std::none_of(mediaSources_.begin(),mediaSources_.end(),[&](const auto& source){return source.id==identifier&&source.root==card->path;}))
    mediaSources_.push_back({identifier,p.attribute("name").value(),card->path,card->name,p.attribute("import-file").value(),p.attribute("source").value()});
  }
  for(auto p:root.children("import")){
   const std::string filename=p.attribute("name").value();
   mediaImports_.push_back(filename+" · "+current.name);mediaImportRoots_.push_back(current.path);
   if(std::none_of(mediaSources_.begin(),mediaSources_.end(),[&](const auto& source){return
       (source.root==current.path&&source.importFile==filename)||source.source==(current.path/"media"/filename).string();})&&mediaSources_.size()<512)
    mediaSources_.push_back({{},filename,current.path,current.name,filename,{}});
  }
  if(++mediaListingRoot_<mediaListingRoots_.size()){
   mediaRoot_=mediaListingRoots_[mediaListingRoot_].path;const auto previous=mediaReturn_;startMedia("media-list");mediaReturn_=previous;return;
  }
  mediaListing_=false;mediaPage_=mediaReturn_==MediaPage::ImportHelp?MediaPage::Imports:MediaPage::Home;
 }else if(serviceOperation_=="media-import"&&mediaOpenImported_){
  mediaOpenImported_=false;mediaId_=root.attribute("id").value();mediaPage_=MediaPage::Manage;
 }else if(serviceOperation_=="media-open"){
  try{mediaPlaylist_=media::readCatalog(root.attribute("catalog").value());mediaGroup_=-1;mediaOffset_=0;mediaGroupOffset_=mediaGroupSelection_=0;mediaPage_=MediaPage::Groups;mediaEpg_={};startMediaEpg("media-epg-status");}
  catch(...){mediaPage_=MediaPage::Message;optionsMenu_.openUtilityText(tr("MEDIA"),tr("Unable to load playlist"));return;}
 }else{if(root.attribute("warnings").as_uint())notify("Some playlist lines could not be read",true);mediaPage_=MediaPage::Home;startMedia("media-list");return;}
 showMedia();
}
void Application::showMedia(){
 if(mediaPage_==MediaPage::EpgSettings){showMediaEpgSettings();return;}
 if(mediaPage_==MediaPage::EpgSources){showMediaEpgSources();return;}
 if(mediaPage_==MediaPage::EpgCountries){showMediaEpgCountries();return;}
 utility_=Utility::Media;std::string title=tr("MEDIA");std::vector<std::string> rows;
 if(mediaPage_==MediaPage::Home){rows={tr("Media options")};for(const auto& p:mediaSources_)rows.push_back(mediaLabel(p.name));}
 else if(mediaPage_==MediaPage::Settings){rows={tr("Add playlist URL / path"),tr("Import from PC"),tr("Browse local files")};}
 else if(mediaPage_==MediaPage::Imports){for(const auto& p:mediaImports_)rows.push_back(mediaLabel(p));if(rows.empty())rows.push_back(tr("No playlists to import"));}
 else if(mediaPage_==MediaPage::ImportHelp){optionsMenu_.openUtilityText(tr("IMPORT FROM PC"),std::string(tr("Copy a .m3u playlist or a .url text file into:"))+"\n\n"+mediaDirectory_+"\n\n"+tr("A .url file contains the complete HTTP/HTTPS playlist address on one line. Copy it using Wi-Fi file sharing or insert the SD card into your computer.")+"\n\n"+tr("Press B to browse imported files."));return;}
 else if(mediaPage_==MediaPage::Manage){title=mediaLabel(mediaName_);rows={tr("Open playlist"),tr("Refresh playlist"),tr("Rename playlist"),tr("Remove playlist"),tr("EPG settings")};}
 else if(mediaPage_==MediaPage::Groups){
  title=mediaLabel(mediaName_)+" · "+std::to_string(mediaOffset_/pageSize+1)+" / "+std::to_string(std::max<std::size_t>(1,(mediaPlaylist_.groups.size()+pageSize-1)/pageSize))+" · "+std::to_string(mediaPlaylist_.groups.size())+" "+tr("Groups");rows={tr("All")};for(int i=mediaOffset_;i<std::min(int(mediaPlaylist_.groups.size()),mediaOffset_+pageSize);++i)rows.push_back(mediaPlaylist_.groups[i].name.empty()?tr("Ungrouped"):mediaLabel(mediaPlaylist_.groups[i].name));
  if(mediaOffset_+pageSize<int(mediaPlaylist_.groups.size()))rows.push_back(tr("Next page"));if(mediaOffset_)rows.push_back(tr("Previous page"));
 }else if(mediaPage_==MediaPage::Entries){
  const auto count=mediaGroup_<0?mediaPlaylist_.entries.size():mediaPlaylist_.groups[mediaGroup_].entries.size();
  title=mediaLabel(mediaGroup_<0?std::string(tr("All")):mediaPlaylist_.groups[mediaGroup_].name)+" · "+std::to_string(mediaOffset_/pageSize+1)+" / "+std::to_string(std::max<std::size_t>(1,(count+pageSize-1)/pageSize))+" · "+std::to_string(count);
  for(std::size_t i=mediaOffset_;i<std::min(count,std::size_t(mediaOffset_+pageSize));++i){const auto& entry=mediaPlaylist_.entries[mediaGroup_<0?i:mediaPlaylist_.groups[mediaGroup_].entries[i]];rows.push_back(mediaLabel(entry.name));}
  if(rows.empty())rows.push_back(tr("No media entries"));
  if(mediaOffset_+pageSize<int(count))rows.push_back(tr("Next page"));if(mediaOffset_)rows.push_back(tr("Previous page"));
 }else return;
 optionsMenu_.openUtility(title,std::move(rows));
 if(mediaPage_==MediaPage::Home){std::vector<std::string> locations{""};for(const auto& source:mediaSources_)locations.push_back(source.storage);optionsMenu_.setUtilityValues(std::move(locations),{});}
 if(mediaPage_==MediaPage::Entries){std::vector<std::string> programmes,times;const auto count=mediaGroup_<0?mediaPlaylist_.entries.size():mediaPlaylist_.groups[mediaGroup_].entries.size();
  for(std::size_t i=mediaOffset_;i<std::min(count,std::size_t(mediaOffset_+pageSize));++i){const auto& entry=mediaPlaylist_.entries[mediaGroup_<0?i:mediaPlaylist_.groups[mediaGroup_].entries[i]];const auto guide=mediaNowNext(entry);programmes.push_back(guide.current?mediaLabel(guide.current->title):std::string{});times.push_back(guide.current?media::programmeTime(*guide.current):std::string{});}
  optionsMenu_.setUtilityAccents(std::move(programmes));const auto size=times.size();optionsMenu_.setUtilityValues(std::move(times),std::vector<bool>(size,false));
 }
if(mediaPage_==MediaPage::Home)optionsMenu_.setUtilitySelection(mediaSourceSelection_);else if(mediaPage_==MediaPage::Groups)optionsMenu_.setUtilitySelection(mediaGroupSelection_);
}
bool Application::handleMediaUtility(OptionsMenu::Request request){
 if(utility_!=Utility::Media)return false;using Request=OptionsMenu::Request;
 if(request==Request::UtilityBack){
  if(mediaPage_==MediaPage::EpgDetails){mediaPage_=MediaPage::Entries;showMedia();optionsMenu_.setUtilitySelection(mediaDetailSelection_);return true;}
  if(mediaPage_==MediaPage::EpgCountries){mediaPage_=MediaPage::EpgSettings;showMediaEpgSettings();optionsMenu_.setUtilitySelection(4);return true;}
  if(mediaPage_==MediaPage::EpgSources){mediaPage_=MediaPage::EpgSettings;showMediaEpgSettings();optionsMenu_.setUtilitySelection(1);return true;}
  if(mediaPage_==MediaPage::EpgSettings){mediaPage_=MediaPage::Manage;showMedia();return true;}
  if(mediaPage_==MediaPage::Busy){serviceJob_.stop();mediaListing_=false;mediaOpenImported_=false;mediaPage_=mediaReturn_;}
  else if(mediaPage_==MediaPage::Home){if(mediaEpgJob_.running())mediaEpgAttempt_=0;mediaEpgJob_.stop();utility_=Utility::None;optionsMenu_.close();return true;}
  else if(mediaPage_==MediaPage::ImportHelp){startMedia("media-list");return true;}
  else if(mediaPage_==MediaPage::Settings)mediaPage_=MediaPage::Home;
  else if(mediaPage_==MediaPage::Entries){mediaPage_=MediaPage::Groups;mediaOffset_=mediaGroupOffset_;}
  else if(mediaPage_==MediaPage::Groups)mediaPage_=MediaPage::Manage;
  else mediaPage_=MediaPage::Home;showMedia();return true;
 }
 if(mediaPage_==MediaPage::EpgSettings && request==Request::UtilitySelect){const auto row=optionsMenu_.utilitySelection();if(row==0)startMediaEpg("media-epg-enable",mediaEpgEnabled_?"false":"true",true);else if(row==1)showMediaEpgSources();else if(row==2)startMediaEpg("media-epg-refresh",{},true);else if(row==4)showMediaEpgCountries();return true;}
 if(mediaPage_==MediaPage::EpgCountries && request==Request::UtilitySelect){const auto row=optionsMenu_.utilitySelection();if(row>=0 && std::size_t(row)<mediaEpgCountries_.size()){const auto country=mediaEpgCountries_[row].id;mediaPage_=MediaPage::EpgSettings;startMediaEpg("media-epg-country",country,true);}return true;}
 if(mediaPage_==MediaPage::EpgSources && request==Request::UtilitySelect){
  const int row=optionsMenu_.utilitySelection();
  if(row==0){textPurpose_=TextPurpose::MediaEpgSource;textEntry_.open(tr("EPG URL / XMLTV PATH"),{},false,4096);}
  else if(std::size_t(row-1)<mediaEpgChoices_.size()){const auto id=mediaEpgChoices_[row-1].id;mediaPage_=MediaPage::EpgSettings;startMediaEpg("media-epg-choice",id,true);}
  return true;
 }
 if(request==Request::ConfirmUtility){startMedia("media-remove");return true;}
 if(request!=Request::UtilitySelect)return true;const auto selected=std::size_t(optionsMenu_.utilitySelection());
 if(mediaPage_==MediaPage::Groups || mediaPage_==MediaPage::Entries){
  const auto count=mediaPage_==MediaPage::Groups?mediaPlaylist_.groups.size():(mediaGroup_<0?mediaPlaylist_.entries.size():mediaPlaylist_.groups[mediaGroup_].entries.size());
  const auto shown=std::min<std::size_t>(pageSize,count-std::min(count,std::size_t(mediaOffset_)));
  const auto navigation=shown+(mediaPage_==MediaPage::Groups?1:0);
  if(selected>=navigation && count){const bool next=selected==navigation && std::size_t(mediaOffset_+pageSize)<count;
   mediaOffset_+=next?pageSize:-pageSize;mediaGroupSelection_=0;showMedia();return true;}
 }
 if(mediaPage_==MediaPage::Home){mediaSourceSelection_=selected;if(selected==0){mediaPage_=MediaPage::Settings;showMedia();}else if(selected-1<mediaSources_.size()){const auto source=mediaSources_[selected-1];mediaRoot_=source.root;mediaId_=source.id;mediaName_=source.name;
 if(source.id.empty()){mediaOpenImported_=true;startMedia("media-import",source.importFile);}else{mediaPage_=MediaPage::Manage;showMedia();}}}
 else if(mediaPage_==MediaPage::Settings){if(selected==0){mediaRoot_=mediaCacheRoot_;textPurpose_=TextPurpose::MediaSource;textEntry_.open(tr("PLAYLIST URL / PATH"),"",false,1024);}else if(selected==1){mediaPage_=MediaPage::ImportHelp;showMedia();}else if(selected==2)openFileManager();}
 else if(mediaPage_==MediaPage::Imports){if(selected<mediaImports_.size()){
 mediaRoot_=mediaImportRoots_[selected];const auto label=mediaImports_[selected];const auto split=label.rfind(" · ");startMedia("media-import",split==std::string::npos?label:label.substr(0,split));}}
 else if(mediaPage_==MediaPage::Manage){if(selected==0)startMedia("media-open");else if(selected==1)startMedia("media-refresh");else if(selected==2){textPurpose_=TextPurpose::MediaRename;textEntry_.open(tr("RENAME PLAYLIST"),mediaName_,false,160);}else if(selected==3)optionsMenu_.confirmUtility(tr("REMOVE PLAYLIST?"));else{optionsMenu_.setUtilitySelection(0);mediaPage_=MediaPage::EpgSettings;showMediaEpgSettings();startMediaEpg("media-epg-status");}}
 else if(mediaPage_==MediaPage::Groups){mediaGroupOffset_=mediaOffset_;mediaGroupSelection_=selected;if(selected==0)mediaGroup_=-1;else{auto group=mediaOffset_+selected-1;if(group>=mediaPlaylist_.groups.size())return true;mediaGroup_=group;}mediaPage_=MediaPage::Entries;mediaOffset_=0;showMedia();}
 else if(mediaPage_==MediaPage::Entries){const auto index=mediaOffset_+selected;const auto count=mediaGroup_<0?mediaPlaylist_.entries.size():mediaPlaylist_.groups[mediaGroup_].entries.size();if(index<count){const auto& entry=mediaPlaylist_.entries[mediaGroup_<0?index:mediaPlaylist_.groups[mediaGroup_].entries[index]];playMedia(entry.url,entry.name);}}
 return true;
}
bool Application::handleMediaKey(SDL_Keycode key){
 if(utility_!=Utility::Media || optionsMenu_.page()!=OptionsMenu::Page::Utility)return false;
 if(key==SDLK_x && mediaPage_==MediaPage::Entries){showMediaEpgDetails();return true;}
 if(key!=SDLK_PAGEUP && key!=SDLK_PAGEDOWN)return false;
 std::size_t count=0;if(mediaPage_==MediaPage::Entries)count=mediaGroup_<0?mediaPlaylist_.entries.size():mediaPlaylist_.groups[mediaGroup_].entries.size();else if(mediaPage_==MediaPage::Groups)count=mediaPlaylist_.groups.size();else return false;
 if(mediaPage_==MediaPage::Groups)mediaGroupSelection_=0;mediaOffset_=std::clamp(mediaOffset_+(key==SDLK_PAGEUP?-pageSize:pageSize),0,int(count?((count-1)/pageSize)*pageSize:0));showMedia();return true;
}
void Application::playMedia(const std::string& source,const std::string& title,bool singleItem){
 mediaPlaying_=true;
 media::MpvExternalPlayer player(std::getenv("RETRORUN_MPV")?std::getenv("RETRORUN_MPV"):"/usr/bin/mpv");
 auto rgb=[](SDL_Color c){return (std::uint32_t(c.r)<<16)|(std::uint32_t(c.g)<<8)|c.b;};
 const auto& c=nativeTheme_.colors;
 media::OverlayPalette palette{rgb(c.text),rgb(c.label),rgb(c.active),rgb(c.focus),rgb(c.overlay),rgb(c.track)};
 media::OverlayLabels labels{tr("Connecting..."),tr("Buffering..."),tr("Paused"),tr("Battery"),"HW","SW"};
 if(wheelVolumeDevice())labels.brightnessKeys="L3 + L1 / R1";
 labels.aspect=tr("Aspect");labels.automatic=tr("Auto");labels.changeAspect=tr("Aspect ratio");
 labels.controls=tr("PLAYBACK CONTROLS");labels.playPause=tr("Play / Pause");labels.back=tr("Return to list");
 labels.leftRight=tr("LEFT / RIGHT");labels.upDown=tr("UP / DOWN");labels.seek10=tr("Seek -10 / +10 s");labels.seek30=tr("Seek -30 / +30 s");labels.seek300=tr("Seek -5 / +5 min");
 labels.volume=tr(singleItem?"Volume":"Next / Previous channel");labels.information=tr(singleItem?"Video information":"Channel information");labels.toggleControls=tr("Show / hide controls");
 labels.hint=tr("START: Info   SELECT: Controls");labels.muted=tr("Muted");labels.charging=tr("Charging");labels.unavailable=tr("Unavailable");
 labels.statistics=tr("VIDEO STATISTICS");labels.sourceFps=tr("Source FPS");labels.outputFps=tr("Video FPS (estimate)");labels.dropped=tr("Dropped frames");labels.decoderDropped=tr("Decoder dropped");labels.sync=tr("A/V sync");labels.cache=tr("Buffer");labels.speed=tr("Read speed");labels.brightness=tr("Brightness");labels.close=tr("Close");labels.noEpg=tr("No EPG available");labels.next=tr("Next programme");labels.scroll=tr("UP / DOWN: Scroll   B: Close");labels.statsControl=tr("Video statistics");labels.epgControl=tr("Programme details");
 player.presentation(title,palette,labels);
 const std::size_t channelCount=singleItem?0:mediaGroup_<0?mediaPlaylist_.entries.size():mediaPlaylist_.groups[mediaGroup_].entries.size();
 std::size_t channel=mediaOffset_+optionsMenu_.utilitySelection();const auto initialChannel=channel;
 auto sampleProgramme=[&]{
  if(channel>=channelCount){player.programme({},{});return;}
  const auto& entry=mediaPlaylist_.entries[mediaGroup_<0?channel:mediaPlaylist_.groups[mediaGroup_].entries[channel]];
  const auto guide=mediaNowNext(entry);player.programme(guide.current?guide.current->title:std::string{},guide.current?media::programmeTime(*guide.current):std::string{},guide.current?guide.current->description:std::string{},guide.next?media::programmeTime(*guide.next)+" · "+guide.next->title+"\n"+guide.next->description:std::string{});
 };
 sampleProgramme();
 std::string currentSource=source;
 auto changeChannel=[&](bool next){
  if(channel>=channelCount || (next?channel+1>=channelCount:channel==0))return;
  const auto target=next?channel+1:channel-1;
  const auto& entry=mediaPlaylist_.entries[mediaGroup_<0?target:mediaPlaylist_.groups[mediaGroup_].entries[target]];
  if(player.load(entry.url)){currentSource=entry.url;channel=target;player.presentation(entry.name,palette,labels);sampleProgramme();}
 };
 auto sampleBattery=[&]{const auto b=readBatteryStatus();player.battery(b.percent,b.power==BatteryStatus::Power::Charging);};
 sampleBattery();auto batteryAt=SDL_GetTicks();
 const char* oldBackground=SDL_GetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS);const std::string previousBackground=oldBackground?oldBackground:"";SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,"1");
 uiSounds_.suspend();backgroundMusic_.stop();musicRequested_=MusicMode::Off;
 const char* driver=SDL_GetCurrentVideoDriver();const bool kms=driver && SDL_strcasecmp(driver,"kmsdrm")==0;
 // Real channel-stop QA showed that retaining KMS scanout buffers is not
 // reliable. Reuse the established game-launch video-only handoff; controller
 // subsystem and all browser/model state remain alive. Desktop keeps its SDL
 // resources. No whole-application teardown or library rescan is performed.
 if(kms){destroyDisplay();SDL_QuitSubSystem(SDL_INIT_VIDEO);}else SDL_HideWindow(window_);
 bool started=singleItem?player.playWithSoftwareDecoder(source):player.play(source);
 bool hardwareStartup=!singleItem && player.usesRg552HardwareDecoder(source);
 const auto playbackAt=SDL_GetTicks();
 std::cout<<"Media playback "<<(started?"started":"unavailable")<<'\n';
 bool triggers[2]={false,false};
 bool selectHeld=false,selectChord=false,brightnessHeld=false;
 bool pendingA=false,pendingB=false;
 auto runSelectChord=[&](bool a,bool b){
  if(a){sampleProgramme();player.showProgramme();}
  else if(b)player.showStatistics();
 };
 Uint32 brightnessAt=0;
 int lastBrightness=-2;
 while(running_ && (player.running() || hardwareStartup)){
  player.update();
  if(hardwareStartup && player.playbackStarted())hardwareStartup=false;
  if(hardwareStartup && (!player.running() || player.failed() || SDL_GetTicks()-playbackAt>=20000)){
   hardwareStartup=false;
   std::cout<<"Media hardware decoding startup failed, retrying in software\n";
   started=player.playWithSoftwareDecoder(currentSource);
  }
  if(!player.running())break;
  bool volumeLimit=false;
  volumeFeedback_.takeLatest(&volumeLimit);
  if(volumeLimit)hapticFeedback_.pulse(SDL_GetTicks());
  if(SDL_GetTicks()-batteryAt>=10000){if(!singleItem)updateMediaEpg();sampleBattery();sampleProgramme();batteryAt=SDL_GetTicks();}SDL_Event event;
  // One efficient SDL input pump every 40 ms; no launcher rendering, polling
  // UI services, animation or media texture work during playback. Battery is sampled
  // only once per ten seconds, directly from the existing cached/sysfs backend.
  SDL_Delay(40);
  if(brightnessHeld && SDL_GetTicks()-brightnessAt>=200){brightnessAt=SDL_GetTicks();try{const int value=brightness_.supported()?brightness_.percent():-1;if(value!=lastBrightness){player.brightness(value);lastBrightness=value;}}catch(...){}}

  while(SDL_PollEvent(&event)){
   if(event.type==SDL_QUIT){running_=false;player.stop();break;}
   SDL_Keycode key=0;
   if(event.type==SDL_KEYDOWN && !event.key.repeat)key=event.key.keysym.sym;
   if(brightnessHeld && event.type==SDL_KEYDOWN && (event.key.keysym.sym==SDLK_VOLUMEUP || event.key.keysym.sym==SDLK_VOLUMEDOWN)){lastBrightness=-2;continue;}
   if(event.type==SDL_CONTROLLERBUTTONDOWN || event.type==SDL_CONTROLLERBUTTONUP){
    const bool down=event.type==SDL_CONTROLLERBUTTONDOWN;
    if(event.cbutton.button==SDL_CONTROLLER_BUTTON_GUIDE || event.cbutton.button==SDL_CONTROLLER_BUTTON_RIGHTSTICK || (event.cbutton.button==SDL_CONTROLLER_BUTTON_LEFTSTICK && wheelVolumeDevice())){brightnessHeld=down;lastBrightness=-2;continue;}
    if(brightnessHeld && (event.cbutton.button==SDL_CONTROLLER_BUTTON_LEFTSHOULDER || event.cbutton.button==SDL_CONTROLLER_BUTTON_RIGHTSHOULDER))continue;
    const auto button=event.cbutton.button;
    if(button==SDL_CONTROLLER_BUTTON_BACK){
     if(down){
      selectHeld=true;
      selectChord=pendingA || pendingB;
      runSelectChord(pendingA,pendingB);
      pendingA=pendingB=false;
     }else{
      if(selectHeld && !selectChord)player.showControls();
      selectHeld=false;
     }
     continue;
    }
    const bool a=button==SDL_CONTROLLER_BUTTON_A;
    const bool b=button==SDL_CONTROLLER_BUTTON_B;
    if(down && selectHeld){
     selectChord=true;
     runSelectChord(a,b);
     continue;
    }
    // A/B resolve on release so SELECT can consume them in either press order.
    if(a || b){
     bool& pending=a?pendingA:pendingB;
     if(!down && pending)key=(a!=settings_.swapMenuAB)?SDLK_RETURN:SDLK_ESCAPE;
     pending=down;
     if(!key)continue;
    }else if(!down)continue;
   }
   if(event.type==SDL_CONTROLLERBUTTONDOWN){switch(event.cbutton.button){case SDL_CONTROLLER_BUTTON_START:key=SDLK_F1;break;case SDL_CONTROLLER_BUTTON_X:key=SDLK_x;break;case SDL_CONTROLLER_BUTTON_Y:key=SDLK_y;break;case SDL_CONTROLLER_BUTTON_DPAD_LEFT:key=SDLK_LEFT;break;case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:key=SDLK_RIGHT;break;case SDL_CONTROLLER_BUTTON_DPAD_UP:key=SDLK_UP;break;case SDL_CONTROLLER_BUTTON_DPAD_DOWN:key=SDLK_DOWN;break;case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:key=SDLK_PAGEUP;break;case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:key=SDLK_PAGEDOWN;break;default:break;}}
   if(event.type==SDL_CONTROLLERAXISMOTION && (event.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERLEFT || event.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT)){int i=event.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERLEFT?0:1;const bool down=event.caxis.value>16000;if(down && !triggers[i]){if(selectHeld)selectChord=true;else player.seekRelative(i?300:-300);}triggers[i]=down;}
   if(key==SDLK_ESCAPE || key==SDLK_BACKSPACE){if(player.dismissPanel())continue;hardwareStartup=false;player.stop();break;}if(key==SDLK_F2 || key==SDLK_TAB)player.showControls();else if(key==SDLK_F1)player.showInformation();else if(key==SDLK_x){sampleProgramme();player.showProgramme();}else if(key==SDLK_F3)player.showStatistics();else if(key==SDLK_y)player.cycleAspect();else if(key==SDLK_RETURN || key==SDLK_SPACE)player.togglePause();else if(key==SDLK_LEFT || key==SDLK_RIGHT)player.seekRelative(key==SDLK_LEFT?-10:10);else if(key==SDLK_PAGEUP || key==SDLK_PAGEDOWN)player.seekRelative(key==SDLK_PAGEUP?-30:30);else if(key==SDLK_UP || key==SDLK_DOWN){if(player.scrollProgramme(key==SDLK_UP?-1:1))continue;if(singleItem)player.volume(key==SDLK_UP?1:-1);else changeChannel(key==SDLK_UP);}
  }
 }
 mediaPlaying_=false;
 const bool failed=!started || player.failed();player.stop();
 if(kms && (SDL_InitSubSystem(SDL_INIT_VIDEO)!=0 || !createDisplay())){std::cerr<<"Media display restore failed\n";running_=false;return;}
 SDL_ShowWindow(window_);SDL_RaiseWindow(window_);SDL_PumpEvents();SDL_FlushEvents(SDL_KEYDOWN,SDL_KEYUP);SDL_FlushEvents(SDL_CONTROLLERAXISMOTION,SDL_CONTROLLERBUTTONUP);
 SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS,previousBackground.empty()?"0":previousBackground.c_str());
 if(!singleItem && channel!=initialChannel){mediaOffset_=int(channel/pageSize)*pageSize;showMedia();optionsMenu_.setUtilitySelection(int(channel%pageSize));}
 if(!singleItem)startMediaEpg("media-epg-status");
 uiSounds_.resume();navigationRepeat_.reset();idle_.reset(SDL_GetTicks());redraw_=true;if(failed)notify("Unable to play stream",true);std::cout<<"Media playback ended\n";
}
