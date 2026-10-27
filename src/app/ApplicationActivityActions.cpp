#include "Application.h"
#include "config/RetroRunMedia.h"
#include "i18n/Messages.h"
#include <pugixml.hpp>
#include <sstream>

void Application::openActivityActions(){
    utility_=Utility::ActivityActions;
    if(activityPage_==ActivityPage::Screenshots)
        optionsMenu_.openUtility(tr("SCREENSHOTS"),{tr("Delete screenshot"),tr("Delete all screenshots"),tr("Refresh")});
    else optionsMenu_.openUtility(tr("LAST PLAYED"),{tr("Game options"),tr("Remove from Last Played"),tr("Clear Last Played")});
}
bool Application::handleActivityActions(OptionsMenu::Request request){
    using Request=OptionsMenu::Request;
    if(utility_!=Utility::ActivityActions && utility_!=Utility::ActivityConfirm && utility_!=Utility::ActivityBusy)return false;
    if(request==Request::UtilityBack){
        if(utility_==Utility::ActivityConfirm){openActivityActions();return true;}
        if(utility_==Utility::ActivityBusy)return true;
        utility_=Utility::None;optionsMenu_.close();return true;
    }
    if(utility_==Utility::ActivityBusy)return true;
    const bool images=activityPage_==ActivityPage::Screenshots;
    if(request==Request::UtilitySelect && utility_==Utility::ActivityActions){
        const int selected=optionsMenu_.utilitySelection();
        if(images && selected==2){utility_=Utility::None;optionsMenu_.close();loadScreenshots(true);return true;}
        if(!images && selected==0){utility_=Utility::None;optionsMenu_.close();openContextMenu();return true;}
        activityDeleteAll_=images?selected==1:selected==2;
        activityDeletePath_.clear();activityDeleteSystem_.clear();
        if(!activityDeleteAll_){
            if(images){const auto* image=screenshots_.selected();if(!image){notify("No screenshots found");return true;}activityDeletePath_=image->path;}
            else {const auto target=contextGame();if(!target.first || !target.second)return true;activityDeletePath_=target.second->path;activityDeleteSystem_=target.first->name;}
        }
        utility_=Utility::ActivityConfirm;
        const char* question=images?(activityDeleteAll_?"Permanently delete all screenshots? This cannot be undone.":"Permanently delete this screenshot? This cannot be undone."):
            (activityDeleteAll_?"Clear Last Played? Games and save files will be kept.":"Remove this entry from Last Played? Games and save files will be kept.");
        std::string body=tr(question);if(!activityDeleteAll_)body+="\n\n"+activityDeletePath_.filename().string();
        optionsMenu_.openUtilityQuestion(tr(images?"SCREENSHOTS":"LAST PLAYED"),std::move(body),tr(images?"Delete":"Remove"));return true;
    }
    if(request==Request::ConfirmUtility && utility_==Utility::ActivityConfirm){
        utility_=Utility::ActivityBusy;serviceJob_.stop();serviceOperation_="activity-delete";
        optionsMenu_.openUtility(tr(images?"SCREENSHOTS":"LAST PLAYED"),{tr("Please wait...")},false);
        bool started=false;
        if(images){
            pugi::xml_document document;auto roots=document.append_child("screenshots");
            for(const auto& path:screenshotDirectories(configuredSystems_,configDirectory_))roots.append_child("root").append_attribute("path")=path.c_str();
            std::ostringstream payload;document.save(payload,"",pugi::format_raw);
            started=serviceJob_.start(systemServiceExecutable_,{"--operation",activityDeleteAll_?"screenshots-delete-all":"screenshots-delete","--path",activityDeletePath_.string()},payload.str(),120);
        }else started=serviceJob_.start(libraryServiceExecutable_,{"--operation",activityDeleteAll_?"clear-recent":"remove-recent","--activity",(configDirectory_/"activity.xml").string(),"--system",activityDeleteSystem_,"--rom",activityDeletePath_.string()});
        if(!started)finishActivityAction();return true;
    }
    return true;
}
void Application::finishActivityAction(){
    const bool ok=serviceJob_.succeeded();
    utility_=Utility::None;optionsMenu_.close();
    if(activityPage_==ActivityPage::Screenshots)loadScreenshots(true);
    else{activityDirty_=true;loadActivity();}
    notify(ok?"Activity updated":"Unable to remove all selected items",!ok);
}
