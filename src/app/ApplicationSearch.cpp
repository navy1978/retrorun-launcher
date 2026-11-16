#include "Application.h"
#include "i18n/Messages.h"
#include <pugixml.hpp>
#include <algorithm>
#include <sstream>

void Application::openSearch(){
    if(!gameStorageAvailable_){notify("Game storage unavailable",true);return;}
    textPurpose_=TextPurpose::Search;
    textEntry_.open(tr("SEARCH ALL GAMES"),searchQuery_);redraw_=true;
}
void Application::handleTextResult(TextEntry::Result result){
    if(result==TextEntry::Result::Cancel){textEntry_.close();pendingAchievementUsername_.clear();manualUsername_.clear();achievementActivityPending_=false;redraw_=true;return;}
    if(result!=TextEntry::Result::Accept)return;
    auto value=textEntry_.value();textEntry_.close();
    if(textPurpose_==TextPurpose::DemoScenePath){startDemoScene("demoscene-setting",value);return;}
    if(textPurpose_==TextPurpose::FreeGamesSearch){freeGamesQuery_=value;freeGamesOffset_=0;startFreeGames("freegames-list");return;}
    if(textPurpose_==TextPurpose::FreeGamesUrl){startFreeGames("freegames-setting",true,"freeGamesUrl",value);return;}
    if(textPurpose_==TextPurpose::MediaEpgSource){if(!value.empty()){mediaPage_=MediaPage::EpgSettings;startMediaEpg("media-epg-source",value,true);}std::fill(value.begin(),value.end(),'\0');return;}
    if(textPurpose_==TextPurpose::MediaSource){if(!value.empty())startMedia("media-add",value);else showMedia();std::fill(value.begin(),value.end(),'\0');return;}
    if(textPurpose_==TextPurpose::MediaRename){if(!value.empty())startMedia("media-rename",value);else showMedia();return;}
    if(textPurpose_==TextPurpose::ArchiveQuery){archiveQuery_=value;archiveSearchPage_=1;if(value.empty()){archivePage_=ArchivePage::Home;showArchive();}else startArchive("archive-search");redraw_=true;return;}
    if(handleManualText(value)){std::fill(value.begin(),value.end(),'\0');redraw_=true;return;}
    if(handleBackupText(value)){std::fill(value.begin(),value.end(),'\0');redraw_=true;return;}
    if(textPurpose_==TextPurpose::FileExtractFolder){
        if(value.empty())return;if(value=="." || value==".." || value.find('/')!=std::string::npos || value.find('\\')!=std::string::npos){notify("Invalid file name",true);return;}
        fileTasks_={{"files-extract",storageRoot_,fileSelected_,storageFolder_/value,false}};utility_=Utility::FileConfirm;
        optionsMenu_.openUtilityQuestion(tr("EXTRACT ARCHIVE"),std::string(tr("Extract into a new folder:"))+"\n"+value+"\n\n"+tr("Existing folders will not be replaced."),tr("Extract"));optionsMenu_.setUtilityFullScreen();return;
    }
    if(textPurpose_==TextPurpose::FileRename || textPurpose_==TextPurpose::FileNewFolder || textPurpose_==TextPurpose::FileNewText){
        if(value.empty()){refreshFileRows();return;}
        if(value=="." || value==".." || value.find('/')!=std::string::npos){notify("Invalid file name",true);return;}
        if(textPurpose_==TextPurpose::FileRename){const auto destination=fileSelected_.parent_path()/value;startFileRequest("files-rename",fileSelected_,destination);fileSelected_=destination;}
        else startFileRequest(textPurpose_==TextPurpose::FileNewFolder?"files-mkdir":"files-create",storageFolder_/value);
    }else if(textPurpose_==TextPurpose::Search)submitSearch(value);
    else if(textPurpose_==TextPurpose::AchievementUsername){
        if(!value.empty()){pendingAchievementUsername_=value;textPurpose_=TextPurpose::AchievementPassword;textEntry_.open(tr("RETROACHIEVEMENTS PASSWORD"),{},true);}
    }else if(textPurpose_==TextPurpose::AchievementPassword){
        pugi::xml_document request;auto account=request.append_child("account");account.append_attribute("username")=pendingAchievementUsername_.c_str();account.append_attribute("password")=value.c_str();
        std::ostringstream output;request.save(output,"",pugi::format_raw);auto secret=output.str();
        startAchievementAccount("achievements-login",secret);std::fill(secret.begin(),secret.end(),'\0');pendingAchievementUsername_.clear();
    }else startNetwork("wifi-connect",value);
    std::fill(value.begin(),value.end(),'\0');
    redraw_=true;
}
void Application::submitSearch(const std::string& query){
    serviceJob_.stop();searchQuery_=query;searchResults_.clear();utility_=Utility::Search;serviceOperation_="search";
    optionsMenu_.openUtility(tr("SEARCH ALL GAMES"),{tr("Searching...")},false);
    if(!serviceJob_.start(libraryServiceExecutable_,{"--operation","search","--systems",systemsConfigPath_.string(),
        "--cache",LibraryCache::defaultDirectory().string(),"--query",query,"--refresh",searchDirty_?"true":"false"})){
        optionsMenu_.openUtility(tr("SEARCH ALL GAMES"),{tr(serviceJob_.error().c_str())},false);
    }
}
void Application::updateServiceJob(){
    if(!serviceJob_.poll())return;
    redraw_=true;
    if(serviceOperation_.rfind("wifi-",0)==0 && !serviceJob_.succeeded()){
        pugi::xml_document errorReply;
        errorReply.load_buffer(serviceJob_.response().data(),serviceJob_.response().size());
        const auto error=errorReply.document_element().attribute("error").value();
        const std::string message=*error?error:serviceJob_.error();
        serviceOperation_.clear();
        if(utility_==Utility::NetworkDetail)showNetworkDetail();else showNetwork();
        notify(message.empty()?"Connection failed; check password and signal":message,true);return;
    }
    if(serviceOperation_=="activity-delete"){finishActivityAction();return;}
    if(serviceOperation_=="activity-finish"){activityDirty_=true;if(navigation_.section()==Navigation::Section::Activity)loadActivity();return;}
    pugi::xml_document document;
    if(!document.load_buffer(serviceJob_.response().data(),serviceJob_.response().size())){
        if(serviceOperation_.rfind("demoscene-",0)==0){auto error=document.append_child("libraryResults");error.append_attribute("error")="Invalid Demo Scene service response";handleDemoSceneReply(error);return;}
        if(serviceOperation_.rfind("freegames-",0)==0){auto error=document.append_child("systemResult");error.append_attribute("error")=serviceJob_.error().empty()?"Invalid Free Games service response":serviceJob_.error().c_str();handleFreeGamesReply(error);return;}
        if(serviceOperation_.rfind("sd2-",0)==0){handleSd2Reply({});return;}
        optionsMenu_.openUtility(tr("REQUEST FAILED"),{tr(serviceJob_.error().empty()?"Invalid service response":serviceJob_.error().c_str())},false);return;
    }
    const auto root=document.document_element();
    if(serviceOperation_.rfind("demoscene-",0)==0){handleDemoSceneReply(root);return;}
    if(serviceOperation_.rfind("freegames-",0)==0){handleFreeGamesReply(root);return;}
    if(serviceOperation_.rfind("tests-",0)==0){handleEmulatorTestsReply(root);return;}
    if(serviceOperation_.rfind("sd2-",0)==0){handleSd2Reply(root);return;}
    if(serviceOperation_.rfind("scripts-",0)==0){handleScriptReply(root);return;}
    if(serviceOperation_.rfind("media-",0)==0){handleMediaReply(root);return;}
    if(serviceOperation_.rfind("archive-",0)==0){handleArchiveReply(root);return;}
    if(serviceOperation_.rfind("volume-",0)==0){handleSystemServiceReply(root);return;}
    if(root.attribute("authRequired").as_bool() && (serviceOperation_=="achievements-games" || serviceOperation_=="achievements-trophies" || serviceOperation_=="achievements-badge")){showAchievementSetup(true);return;}
    if(serviceOperation_=="achievements-badge" && (!serviceJob_.succeeded() || *root.attribute("error").value())){
        optionsMenu_.setUtilityPreview({},tr("Badge unavailable"),false);return;
    }
    if(serviceOperation_.rfind("manual-",0)==0){handleManualReply(root);return;}
    if(serviceOperation_.rfind("backup-",0)==0 || serviceOperation_.rfind("cloud-",0)==0){handleBackupReply(root);return;}
    if(serviceOperation_.rfind("files-",0)==0){handleFileReply(root);return;}
    if(!serviceJob_.succeeded() || *root.attribute("error").value()){
        if(serviceOperation_.rfind("cores-",0)==0 && serviceOperation_!="cores-status")utility_=Utility::CoreUpdateActions;
        const auto message=*root.attribute("error").value()?root.attribute("error").value():serviceJob_.error().c_str();
        optionsMenu_.openUtility(tr("REQUEST FAILED"),{tr(message)},false);return;
    }
    if(serviceOperation_=="search"){
        searchDirty_=false;std::vector<std::string> rows;
        for(auto item:root.children("game")){
            if(searchResults_.size()>=100)break;
            searchResults_.push_back({item.attribute("system").value(),item.attribute("path").value(),item.attribute("title").value()});
            const auto* name=item.attribute("systemName").value();
            rows.push_back(searchResults_.back().title+" · "+(*name?name:searchResults_.back().system));
        }
        std::string title=tr("SEARCH RESULTS");title+=" · "+std::to_string(searchResults_.size())+" / "+std::to_string(root.attribute("total").as_ullong());
        if(rows.empty())rows.push_back(tr("No matching games"));
        optionsMenu_.openUtility(std::move(title),std::move(rows),!searchResults_.empty());
    }else handleSystemServiceReply(root);
}
void Application::selectSearchResult(){
    const auto index=static_cast<std::size_t>(optionsMenu_.utilitySelection());if(index>=searchResults_.size())return;
    const auto& result=searchResults_[index];
    const auto found=std::find_if(systems_.begin(),systems_.end(),[&](const System& system){return system.name==result.system;});
    if(found==systems_.end()){notify("Game unavailable; refresh the library",true);return;}
    try{
        const auto games=library_.games(*found,configDirectory_);
        const auto game=std::find_if(games->begin(),games->end(),[&](const Game& item){return item.path==result.path;});
        if(game==games->end()){notify("Game unavailable; refresh the library",true);return;}
        // Enter the existing Systems/game context so firmware confirmation and
        // return-to-launcher use the normal pipeline and original ROM identity.
        navigation_.select(Navigation::Section::Systems);systemList_.selectSystem(found->name);
        gameList_.setSharedContent(&*found,games);gameList_.selectGame(game->path);view_=View::Games;
        utility_=Utility::None;optionsMenu_.close();selectGame();
    }catch(const std::exception& error){notify(error.what(),true);}
}
