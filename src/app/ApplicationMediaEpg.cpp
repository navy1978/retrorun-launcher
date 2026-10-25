#include "Application.h"
#include "i18n/Messages.h"
#include <ctime>
#include <iostream>
#include <sstream>
namespace {
std::string epgDate(std::int64_t value){if(!value)return tr("Never");std::time_t time=value;std::tm local{};localtime_r(&time,&local);char text[40]{};std::strftime(text,sizeof(text),"%Y-%m-%d %H:%M",&local);return text;}
}
void Application::startMediaEpg(const std::string& operation,const std::string& value,bool manual){
 if(mediaId_.empty())return;
 if(mediaEpgId_!=mediaId_){mediaEpg_={};mediaEpgMatcher_.reset();mediaEpgEnabled_=mediaEpgConfigured_=false;mediaEpgUpdated_=mediaEpgAttempt_=0;}
 mediaEpgJob_.stop();if(operation=="media-epg-source" || (operation=="media-epg-enable" && value=="true"))mediaEpgAttempt_=0;mediaEpgId_=mediaId_;mediaEpgOperation_=operation;mediaEpgManual_=manual;
 std::vector<std::string> args{"--operation",operation,"--preferences",(configDirectory_/"launcher.xml").string(),"--root",mediaRoot_.string(),"--identifier",mediaId_};
 if(operation=="media-epg-enable")args.insert(args.end(),{"--value",value});
 if(operation=="media-epg-refresh"){mediaEpgAttempt_=std::time(nullptr);std::cout<<"IPTV EPG: refreshing in background\n";}
 if(!mediaEpgJob_.start(systemServiceExecutable_,std::move(args),operation=="media-epg-source"?value:"",365,false,true) && manual)notify("EPG service unavailable",true);
 if(mediaPage_==MediaPage::EpgSettings)showMediaEpgSettings();
}
void Application::updateMediaEpg(){
 const auto now=std::time(nullptr);
 if(mediaEpgJob_.poll() && mediaEpgId_==mediaId_){
  pugi::xml_document document;bool valid=document.load_buffer(mediaEpgJob_.response().data(),mediaEpgJob_.response().size());const auto result=document.document_element();
  if(!valid || !mediaEpgJob_.succeeded() || *result.attribute("error").value()){
   std::cerr<<"IPTV EPG: refresh/status unavailable, retaining cached guide\n";if(mediaEpgManual_)notify("EPG update failed; cached guide retained",true);
  }else{
   mediaEpgEnabled_=result.attribute("enabled").as_bool();mediaEpgConfigured_=result.attribute("configured").as_bool();mediaEpgUpdated_=result.attribute("updated").as_llong();
   const auto* path=result.attribute("cache").value();
   if(*path && mediaEpgEnabled_){try{mediaEpg_=media::readEpg(path);std::cout<<"IPTV EPG: loaded "<<mediaEpg_.channels.size()<<" channels, cache age "<<std::max<std::int64_t>(0,now-mediaEpgUpdated_)/3600<<"h\n";mediaEpgMatcher_=std::make_unique<media::EpgMatcher>(mediaEpg_.channels);}catch(...){mediaEpg_={};mediaEpgMatcher_.reset();mediaEpgUpdated_=0;}}
   else{mediaEpg_={};mediaEpgMatcher_.reset();}
   const bool refresh=(mediaEpgOperation_=="media-epg-source" || mediaEpgOperation_=="media-epg-enable" || mediaEpgOperation_=="media-epg-status") && mediaEpgEnabled_ && mediaEpgConfigured_ && (result.attribute("refreshRequired").as_bool() || mediaEpgUpdated_==0 || mediaEpgUpdated_>now+600 || now-mediaEpgUpdated_>=86400) && now-mediaEpgAttempt_>=3600;
   if(refresh)startMediaEpg("media-epg-refresh",{},mediaEpgManual_);
  }
  if(utility_==Utility::Media){if(mediaPage_==MediaPage::EpgSettings)showMediaEpgSettings();else if(mediaPage_==MediaPage::EpgDetails)showMediaEpgDetails(true);else if(mediaPage_==MediaPage::Entries){const int selected=optionsMenu_.utilitySelection();showMedia();optionsMenu_.setUtilitySelection(selected);}redraw_=true;}
 }
 if(utility_!=Utility::Media || SDL_GetTicks()-mediaEpgTick_<10000)return;mediaEpgTick_=SDL_GetTicks();
 if(mediaPage_==MediaPage::EpgDetails && mediaDetailSelection_>=0){const auto index=std::size_t(mediaOffset_+mediaDetailSelection_);const auto count=mediaGroup_<0?mediaPlaylist_.entries.size():mediaPlaylist_.groups[mediaGroup_].entries.size();if(index<count){const auto& e=mediaPlaylist_.entries[mediaGroup_<0?index:mediaPlaylist_.groups[mediaGroup_].entries[index]];const auto info=mediaNowNext(e);if((info.current?info.current->start:0)!=mediaEpgDetailCurrent_ || (info.next?info.next->start:0)!=mediaEpgDetailNext_)showMediaEpgDetails(true);optionsMenu_.setUtilityProgress(info.current?info.progress:-1);redraw_=true;}}
 else if(mediaPage_==MediaPage::Entries && now%60<10 && mediaEpgEnabled_){const auto selected=optionsMenu_.utilitySelection();showMedia();optionsMenu_.setUtilitySelection(selected);redraw_=true;}
 // A bounded ten-second tick checks age while Media is visible; no I/O is
 // performed unless a daily refresh is actually due. Playback owns its own
 // loop and cancels the EPG worker before handing off the display.
 if(!mediaEpgJob_.running() && !serviceJob_.running() && !textEntry_.isOpen() && mediaEpgEnabled_ && mediaEpgConfigured_ && (mediaPage_==MediaPage::Groups || mediaPage_==MediaPage::Entries || mediaPage_==MediaPage::EpgSettings) && (mediaEpgUpdated_==0 || now-mediaEpgUpdated_>=86400 || mediaEpgUpdated_>now+600) && now-mediaEpgAttempt_>=3600)startMediaEpg("media-epg-refresh");
}
media::NowNext Application::mediaNowNext(const media::MediaEntry& entry)const{
 if(!mediaEpgEnabled_ || !mediaEpgMatcher_)return {};const auto id=mediaEpgMatcher_->match(entry);const auto at=mediaEpg_.programmes.find(id);return at==mediaEpg_.programmes.end()?media::NowNext{}:media::nowNext(at->second,std::time(nullptr));
}
void Application::showMediaEpgSettings(){
 utility_=Utility::Media;const int selection=mediaPage_==MediaPage::EpgSettings?optionsMenu_.utilitySelection():0;mediaPage_=MediaPage::EpgSettings;
 optionsMenu_.openUtility(tr("EPG SETTINGS"),{tr("EPG enabled"),tr("EPG URL / local XMLTV"),tr(mediaEpgJob_.running()?"Updating EPG...":"Refresh EPG"),tr("Last EPG update")});
 optionsMenu_.setUtilityValues({tr(mediaEpgEnabled_?"ON":"OFF"),tr(mediaEpgConfigured_?"Configured":"Not configured"),{},epgDate(mediaEpgUpdated_)},{mediaEpgEnabled_,false,false,false});optionsMenu_.setUtilitySelection(selection);redraw_=true;
}
void Application::showMediaEpgDetails(bool refresh){
 if(!refresh)mediaDetailSelection_=optionsMenu_.utilitySelection();const auto selected=std::size_t(mediaOffset_+mediaDetailSelection_);const auto count=mediaGroup_<0?mediaPlaylist_.entries.size():mediaPlaylist_.groups[mediaGroup_].entries.size();if(selected>=count)return;
 const auto& entry=mediaPlaylist_.entries[mediaGroup_<0?selected:mediaPlaylist_.groups[mediaGroup_].entries[selected]];const auto info=mediaNowNext(entry);std::string body;
 if(info.current)body=std::string(tr("Current programme"))+"\n"+media::programmeTime(*info.current)+"\n"+info.current->title+"\n\n"+info.current->description;
 if(info.next)body+="\n\n"+std::string(tr("Next programme"))+"\n"+media::programmeTime(*info.next)+"\n"+info.next->title;
 mediaEpgDetailCurrent_=info.current?info.current->start:0;mediaEpgDetailNext_=info.next?info.next->start:0;
 if(body.empty())body=tr("No EPG available");mediaPage_=MediaPage::EpgDetails;optionsMenu_.openUtilityText(entry.name,body);optionsMenu_.setUtilityFullScreen();optionsMenu_.setUtilityProgress(info.current?info.progress:-1);redraw_=true;
}
