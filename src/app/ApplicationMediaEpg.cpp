#include "Application.h"
#include "i18n/Messages.h"
#include <ctime>
#include <iostream>
#include <sstream>
namespace {
std::string epgSourceLabel(const std::string& id,const std::string& label){
 if(id=="custom")return tr("Custom guide");
 if(id.rfind("playlist:",0)==0)return std::string(tr("Playlist guide"))+" "+label.substr(label.find_last_of(' ')+1);
 return tr(label.c_str());
}
std::string epgDate(std::int64_t value){if(!value)return tr("Never");std::time_t time=value;std::tm local{};localtime_r(&time,&local);char text[40]{};std::strftime(text,sizeof(text),"%Y-%m-%d %H:%M",&local);return text;}
}
void Application::startMediaEpg(const std::string& operation,const std::string& value,bool manual){
 if(mediaId_.empty())return;
 // Opening the same playlist/settings must not cancel its in-flight refresh.
 if(operation=="media-epg-status" && mediaEpgId_==mediaId_ && mediaEpgJob_.running())return;
 if(mediaEpgId_!=mediaId_){mediaEpg_={};mediaEpgEnabled_=mediaEpgConfigured_=mediaEpgFailed_=mediaEpgInvalidated_=false;mediaEpgUpdated_=mediaEpgAttempt_=0;mediaEpgChoices_.clear();mediaEpgCountries_.clear();mediaEpgCountry_.clear();mediaEpgChoice_.clear();mediaEpgSourceLabel_.clear();}
 mediaEpgJob_.stop();if(operation=="media-epg-source" || (operation=="media-epg-choice" || operation=="media-epg-country") || (operation=="media-epg-enable" && value=="true"))mediaEpgAttempt_=0;mediaEpgId_=mediaId_;mediaEpgOperation_=operation;mediaEpgManual_=manual;
 std::vector<std::string> args{"--operation",operation,"--preferences",(configDirectory_/"launcher.xml").string(),"--root",mediaRoot_.string(),"--identifier",mediaId_};
 if(!mediaCacheRoot_.empty())args.insert(args.end(),{"--cache-root",mediaCacheRoot_.string()});
 if(!gameStorages_.empty())args.insert(args.end(),{"--per-card","true","--legacy-catalog",mediaRoot_==mediaCacheRoot_?"true":"false"});
 if(operation=="media-epg-enable" || (operation=="media-epg-choice" || operation=="media-epg-country"))args.insert(args.end(),{"--value",value});
 if(operation=="media-epg-refresh"){mediaEpgFailed_=false;mediaEpgAttempt_=std::time(nullptr);std::cout<<"IPTV EPG: refreshing in background\n";}
 if(!mediaEpgJob_.start(systemServiceExecutable_,std::move(args),operation=="media-epg-source"?value:"",365,false,true) && manual && !textEntry_.isOpen())notify("EPG service unavailable",true);
 if(mediaPage_==MediaPage::EpgSettings)showMediaEpgSettings();
}
void Application::updateMediaEpg(){
 const auto now=std::time(nullptr);
 if(mediaEpgJob_.poll() && mediaEpgId_==mediaId_){
  pugi::xml_document document;bool valid=document.load_buffer(mediaEpgJob_.response().data(),mediaEpgJob_.response().size());const auto result=document.document_element();
  const bool rejected=finishTextSubmission(mediaEpgJob_,valid?result:pugi::xml_node{});
  if(!valid || !mediaEpgJob_.succeeded() || *result.attribute("error").value()){
   mediaEpgFailed_=true;
   std::cerr<<"IPTV EPG: refresh/status unavailable, retaining cached guide\n";if(mediaEpgManual_ && !mediaPlaying_ && !rejected)notify("EPG update failed; cached guide retained",true);
  }else{
   mediaEpgFailed_=false;mediaEpgInvalidated_=result.attribute("refreshRequired").as_bool();
   mediaEpgCountry_=result.attribute("country").value();mediaEpgCountries_.clear();for(auto row:result.children("epgCountry"))mediaEpgCountries_.push_back({row.attribute("id").value(),row.attribute("label").value()});
   mediaEpgChoice_=result.attribute("choice").value();mediaEpgSourceLabel_=result.attribute("sourceLabel").value();mediaEpgChoices_.clear();
   for(auto row:result.children("epgChoice"))mediaEpgChoices_.push_back({row.attribute("id").value(),row.attribute("label").value()});
   mediaEpgEnabled_=result.attribute("enabled").as_bool();mediaEpgConfigured_=result.attribute("configured").as_bool();mediaEpgUpdated_=result.attribute("updated").as_llong();
   const auto* path=result.attribute("cache").value();
   if(*path && mediaEpgEnabled_){try{mediaEpg_=media::readEpg(path);std::cout<<"IPTV EPG: loaded "<<mediaEpg_.channels.size()<<" channels, cache age "<<std::max<std::int64_t>(0,now-mediaEpgUpdated_)/3600<<"h\n";}catch(...){mediaEpg_={};mediaEpgUpdated_=0;}}
   else{mediaEpg_={};}
   const bool refresh=(mediaEpgOperation_=="media-epg-source" || (mediaEpgOperation_=="media-epg-choice" || mediaEpgOperation_=="media-epg-country") || mediaEpgOperation_=="media-epg-enable" || mediaEpgOperation_=="media-epg-status") && mediaEpgEnabled_ && mediaEpgConfigured_ && media::epgNeedsRefresh(mediaEpgUpdated_,mediaEpgAttempt_,now,mediaEpgInvalidated_ || (mediaEpgUpdated_>0 && mediaEpg_.coverageEnd<=now));
   if(refresh)startMediaEpg("media-epg-refresh",{},mediaEpgManual_);
  }
  if(!mediaPlaying_ && utility_==Utility::Media){if(mediaPage_==MediaPage::EpgSettings)showMediaEpgSettings();else if(mediaPage_==MediaPage::EpgSources)showMediaEpgSources();else if(mediaPage_==MediaPage::EpgDetails)showMediaEpgDetails(true);else if(mediaPage_==MediaPage::Entries){const int selected=optionsMenu_.utilitySelection();showMedia();optionsMenu_.setUtilitySelection(selected);}redraw_=true;}
 }
 if(utility_!=Utility::Media || SDL_GetTicks()-mediaEpgTick_<10000)return;mediaEpgTick_=SDL_GetTicks();
 if(!mediaPlaying_ && mediaPage_==MediaPage::EpgDetails && mediaDetailSelection_>=0){const auto index=std::size_t(mediaOffset_+mediaDetailSelection_);const auto count=mediaGroup_<0?mediaPlaylist_.entries.size():mediaPlaylist_.groups[mediaGroup_].entries.size();if(index<count){const auto& e=mediaPlaylist_.entries[mediaGroup_<0?index:mediaPlaylist_.groups[mediaGroup_].entries[index]];const auto info=mediaNowNext(e);if((info.current?info.current->start:0)!=mediaEpgDetailCurrent_ || (info.next?info.next->start:0)!=mediaEpgDetailNext_)showMediaEpgDetails(true);optionsMenu_.setUtilityProgress(info.current?info.progress:-1);redraw_=true;}}
 else if(!mediaPlaying_ && mediaPage_==MediaPage::Entries && now%60<10 && mediaEpgEnabled_){const auto selected=optionsMenu_.utilitySelection();showMedia();optionsMenu_.setUtilitySelection(selected);redraw_=true;}
 if(!mediaPlaying_ && mediaPage_==MediaPage::EpgSettings)showMediaEpgSettings();
 // A bounded ten-second tick checks age while Media is visible; no I/O is
 // performed unless a daily refresh is actually due. Playback owns its own
 // loop polls only this background EPG job on its existing ten-second tick;
 // no UI/texture work occurs while the player owns the display.
 if(!mediaEpgJob_.running() && !serviceJob_.running() && !textEntry_.isOpen() && mediaEpgEnabled_ && mediaEpgConfigured_ && (mediaPage_==MediaPage::Groups || mediaPage_==MediaPage::Entries || mediaPage_==MediaPage::EpgSettings || mediaPage_==MediaPage::Manage) && media::epgNeedsRefresh(mediaEpgUpdated_,mediaEpgAttempt_,now,mediaEpgInvalidated_ || (mediaEpgUpdated_>0 && mediaEpg_.coverageEnd<=now)))startMediaEpg("media-epg-refresh");
}
media::NowNext Application::mediaNowNext(const media::MediaEntry& entry)const{
 return mediaEpgEnabled_?media::cachedNowNext(mediaEpg_,entry,std::time(nullptr)):media::NowNext{};
}
void Application::showMediaEpgSettings(){
 utility_=Utility::Media;const int selection=mediaPage_==MediaPage::EpgSettings?optionsMenu_.utilitySelection():0;mediaPage_=MediaPage::EpgSettings;
 std::string country=tr("Not configured");for(const auto& c:mediaEpgCountries_)if(c.id==mediaEpgCountry_)country=tr(c.name.c_str());
 const auto now=std::time(nullptr);
 const auto status=tr(!mediaEpgEnabled_?"Disabled":!mediaEpgConfigured_?"Not configured":mediaEpgJob_.running()?"Updating EPG...":mediaEpgFailed_?"Update failed":!mediaEpgUpdated_?"Unavailable":mediaEpg_.coverageEnd<=now?"Expired":mediaEpgInvalidated_ || media::epgNeedsRefresh(mediaEpgUpdated_,0,now)?"Update due":"Valid");
 optionsMenu_.openUtility(tr("EPG SETTINGS"),{tr("EPG enabled"),tr("EPG source"),tr(mediaEpgJob_.running()?"Updating EPG...":"Refresh EPG"),tr("EPG status"),tr("EPG Country"),tr("Last EPG update"),tr("Guide available until"),tr("Channels Matched"),tr("Update"),tr("Last refresh attempt")});
 optionsMenu_.setUtilityValues({tr(mediaEpgEnabled_?"ON":"OFF"),mediaEpgConfigured_?epgSourceLabel(mediaEpgChoice_,mediaEpgSourceLabel_):std::string(tr("Not configured")),{},status,country,epgDate(mediaEpgUpdated_),epgDate(mediaEpg_.coverageEnd),std::to_string(mediaEpg_.statistics.playlist?mediaEpg_.statistics.matched:mediaEpg_.bindings.size())+" / "+std::to_string(mediaPlaylist_.entries.size()),tr("Daily"),epgDate(mediaEpgAttempt_)},{mediaEpgEnabled_,false,false,false,false,false,false,false,false,false});optionsMenu_.setUtilitySelection(selection);redraw_=true;
}
void Application::showMediaEpgSources(){
 const int selected=mediaPage_==MediaPage::EpgSources?optionsMenu_.utilitySelection():0;mediaPage_=MediaPage::EpgSources;
 std::vector<std::string> rows{tr("Custom URL / local XMLTV")},values{mediaEpgChoice_=="custom"?tr("Configured"):""};std::vector<bool> active{mediaEpgChoice_=="custom"};
 for(const auto& source:mediaEpgChoices_){rows.push_back(epgSourceLabel(source.id,source.name));values.push_back("");active.push_back(source.id==mediaEpgChoice_);}
 optionsMenu_.openUtility(tr("EPG SOURCE"),std::move(rows));optionsMenu_.setUtilityValues(std::move(values),std::move(active));optionsMenu_.setUtilitySelection(selected);redraw_=true;
}
void Application::showMediaEpgCountries(){
 mediaPage_=MediaPage::EpgCountries;std::vector<std::string> rows;std::vector<bool> active;
 for(const auto& c:mediaEpgCountries_){rows.push_back(tr(c.name.c_str()));active.push_back(c.id==mediaEpgCountry_);}
 optionsMenu_.openUtility(tr("EPG Country"),rows);optionsMenu_.setUtilityValues(std::vector<std::string>(rows.size()),active);redraw_=true;
}
void Application::showMediaEpgDetails(bool refresh){
 if(!refresh)mediaDetailSelection_=optionsMenu_.utilitySelection();const auto selected=std::size_t(mediaOffset_+mediaDetailSelection_);const auto count=mediaGroup_<0?mediaPlaylist_.entries.size():mediaPlaylist_.groups[mediaGroup_].entries.size();if(selected>=count)return;
 const auto& entry=mediaPlaylist_.entries[mediaGroup_<0?selected:mediaPlaylist_.groups[mediaGroup_].entries[selected]];const auto info=mediaNowNext(entry);std::string body;
 if(info.current)body=std::string(tr("Current programme"))+"\n"+media::programmeTime(*info.current)+"\n"+info.current->title+"\n\n"+info.current->description;
 if(info.next)body+="\n\n"+std::string(tr("Next programme"))+"\n"+media::programmeTime(*info.next)+"\n"+info.next->title;
 mediaEpgDetailCurrent_=info.current?info.current->start:0;mediaEpgDetailNext_=info.next?info.next->start:0;
 if(body.empty())body=tr("No EPG available");mediaPage_=MediaPage::EpgDetails;optionsMenu_.openUtilityText(entry.name,body);optionsMenu_.setUtilityFullScreen();optionsMenu_.setUtilityProgress(info.current?info.progress:-1);redraw_=true;
}
