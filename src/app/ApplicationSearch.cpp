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
    if(result==TextEntry::Result::Cancel){
        const bool canceling=textSubmission_!=nullptr;
        if(canceling && textPurpose_!=TextPurpose::WifiPassword && textPurpose_!=TextPurpose::MediaSource &&
           textPurpose_!=TextPurpose::ArchiveQuery)return;
        textSubmission_=nullptr;
        textEntry_.close();pendingAchievementUsername_.clear();manualUsername_.clear();achievementActivityPending_=false;
        if(canceling)handleMenuAction(OptionsMenu::Action::Back);
        redraw_=true;return;
    }
    if(result!=TextEntry::Result::Accept)return;
    auto value=textEntry_.value();
    submitText(value);
    std::fill(value.begin(),value.end(),'\0');
    redraw_=true;
}
void Application::awaitTextSubmission(ServiceJob& job){
    if(!job.running()){
        textEntry_.showError(tr(job.error().empty()?"Service unavailable":job.error().c_str()));
        return;
    }
    textSubmission_=&job;
    textEntry_.setSubmitting();
}
bool Application::finishTextSubmission(ServiceJob& job,pugi::xml_node root){
    if(textSubmission_!=&job)return false;
    textSubmission_=nullptr;
    const auto* error=root.attribute("error").value();
    if(!root || !job.succeeded() || *error){
        textEntry_.showError(tr(*error?error:job.error().empty()?"Invalid service response":job.error().c_str()));
        return true;
    }
    textEntry_.close();
    if(textPurpose_==TextPurpose::AchievementPassword)pendingAchievementUsername_.clear();
    if(textPurpose_==TextPurpose::ManualPassword)manualUsername_.clear();
    return false;
}
void Application::submitText(const std::string& value){
    const auto invalidName=[&]{return value.empty() || value=="." || value==".." ||
        value.find('/')!=std::string::npos || value.find('\\')!=std::string::npos;};
    switch(textPurpose_){
    case TextPurpose::ScrapeTitle:
        if(value.find_first_not_of(" \t")==std::string::npos){textEntry_.showError(tr("Enter a search title"));return;}
        scrapeTitleQuery_=value;
        startScrapeTitle(value,false);
        return;
    case TextPurpose::DemoScenePath:startDemoScene("demoscene-setting",value);break;
    case TextPurpose::FreeGamesSearch:freeGamesQuery_=value;freeGamesOffset_=0;startFreeGames("freegames-list");break;
    case TextPurpose::FreeGamesUrl:startFreeGames("freegames-setting",true,"freeGamesUrl",value);break;
    case TextPurpose::MediaEpgSource:
    case TextPurpose::MediaSource:
    case TextPurpose::MediaRename:
        if(value.empty()){textEntry_.showError(tr("Enter a value"));return;}
        if(textPurpose_==TextPurpose::MediaEpgSource){
            if(mediaId_.empty()){textEntry_.showError(tr("Media service unavailable"));return;}
            mediaPage_=MediaPage::EpgSettings;startMediaEpg("media-epg-source",value,true);
            awaitTextSubmission(mediaEpgJob_);return;
        }
        startMedia(textPurpose_==TextPurpose::MediaSource?"media-add":"media-rename",value);break;
    case TextPurpose::ArchiveQuery:
        archiveQuery_=value;archiveSearchPage_=1;
        if(value.empty()){textEntry_.close();archivePage_=ArchivePage::Home;showArchive();return;}
        startArchive("archive-search");break;
    case TextPurpose::ManualUsername:handleManualText(value);return;
    case TextPurpose::ManualPassword:handleManualText(value);break;
    case TextPurpose::BackupAccountField:
        if(handleBackupText(value))textEntry_.close();
        return;
    case TextPurpose::BackupAccountRename:
        if(value.empty()){textEntry_.showError(tr("Enter a value"));return;}
        handleBackupText(value);break;
    case TextPurpose::FileExtractFolder:
    case TextPurpose::FileRename:
    case TextPurpose::FileNewFolder:
    case TextPurpose::FileNewText:
        if(invalidName()){textEntry_.showError(tr("Invalid file name"));return;}
        if(textPurpose_==TextPurpose::FileExtractFolder){
            const auto destination=storageFolder_/value;
            std::error_code error;
            if(std::filesystem::exists(std::filesystem::symlink_status(destination,error))){
                textEntry_.showError(tr("Destination already exists"));return;
            }
            textEntry_.close();
            fileTasks_={{"files-extract",storageRoot_,fileSelected_,destination,false}};utility_=Utility::FileConfirm;
            optionsMenu_.openUtilityQuestion(tr("EXTRACT ARCHIVE"),std::string(tr("Extract into a new folder:"))+"\n"+value+"\n\n"+tr("Existing folders will not be replaced."),tr("Extract"));optionsMenu_.setUtilityFullScreen();return;
        }
        if(textPurpose_==TextPurpose::FileRename)
            startFileRequest("files-rename",fileSelected_,fileSelected_.parent_path()/value);
        else startFileRequest(textPurpose_==TextPurpose::FileNewFolder?"files-mkdir":"files-create",storageFolder_/value);
        break;
    case TextPurpose::Search:submitSearch(value);break;
    case TextPurpose::AchievementUsername:
        if(value.empty()){textEntry_.showError(tr("Enter a value"));return;}
        pendingAchievementUsername_=value;textPurpose_=TextPurpose::AchievementPassword;
        textEntry_.open(tr("RETROACHIEVEMENTS PASSWORD"),{},true);return;
    case TextPurpose::AchievementPassword:{
        if(value.empty()){textEntry_.showError(tr("Enter a password"));return;}
        pugi::xml_document request;auto account=request.append_child("account");account.append_attribute("username")=pendingAchievementUsername_.c_str();account.append_attribute("password")=value.c_str();
        std::ostringstream output;request.save(output,"",pugi::format_raw);auto secret=output.str();
        startAchievementAccount("achievements-login",secret);std::fill(secret.begin(),secret.end(),'\0');break;
    }
    case TextPurpose::NetworkHostname:startNetworkAccess("hostname",value);break;
    case TextPurpose::SshPassword:startNetworkAccess("ssh-password",{},value);break;
    case TextPurpose::SambaPassword:startNetworkAccess("samba-password",{},value);break;
    case TextPurpose::WifiPassword:startNetwork("wifi-connect",value);break;
    }
    awaitTextSubmission(serviceJob_);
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
    if(serviceOperation_=="activity-delete"){finishActivityAction();return;}
    if(serviceOperation_=="activity-finish"){activityDirty_=true;if(navigation_.section()==Navigation::Section::Activity)loadActivity();return;}
    pugi::xml_document document;
    const bool valid=document.load_buffer(serviceJob_.response().data(),serviceJob_.response().size());
    const auto root=document.document_element();
    const bool renameSubmitted=textSubmission_==&serviceJob_ && serviceOperation_=="files-rename";
    const auto renameDestination=renameSubmitted?fileSelected_.parent_path()/textEntry_.value():std::filesystem::path{};
    const bool rejected=finishTextSubmission(serviceJob_,valid?root:pugi::xml_node{});
    if(serviceOperation_.rfind("wifi-",0)==0 && (!serviceJob_.succeeded() || *root.attribute("error").value())){
        const auto* error=root.attribute("error").value();
        const std::string message=*error?error:serviceJob_.error();
        serviceOperation_.clear();
        if(utility_==Utility::NetworkDetail)showNetworkDetail();else showNetwork();
        if(!rejected)notify(message.empty()?"Connection failed; check password and signal":message,true);
        return;
    }
    if(rejected && serviceOperation_.rfind("network-access-",0)==0){
        const int row=textPurpose_==TextPurpose::NetworkHostname?0:textPurpose_==TextPurpose::SshPassword?2:5;
        showNetworkAccess();optionsMenu_.setUtilitySelection(row);return;
    }
    if(rejected && serviceOperation_.rfind("files-",0)==0){
        refreshFileRows();return;
    }
    if(renameSubmitted && !rejected)fileSelected_=renameDestination;
    if(!valid){
        if(serviceOperation_.rfind("demoscene-",0)==0){auto error=document.append_child("libraryResults");error.append_attribute("error")="Invalid Demo Scene service response";handleDemoSceneReply(error);return;}
        if(serviceOperation_.rfind("freegames-",0)==0){auto error=document.append_child("systemResult");error.append_attribute("error")=serviceJob_.error().empty()?"Invalid Free Games service response":serviceJob_.error().c_str();handleFreeGamesReply(error);return;}
        if(serviceOperation_=="files-extract"){handleFileReply({});return;}
        if(serviceOperation_.rfind("sd2-",0)==0){handleSd2Reply({});return;}
        if(serviceOperation_.rfind("network-access-",0)==0){handleNetworkAccessReply({});return;}
        optionsMenu_.openUtility(tr("REQUEST FAILED"),{tr(serviceJob_.error().empty()?"Invalid service response":serviceJob_.error().c_str())},false);return;
    }
    if(serviceOperation_.rfind("network-access-",0)==0){handleNetworkAccessReply(root);return;}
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

void Application::startScrapeTitle(const std::string& value,bool apply)
{
    if(scrapeJob_.running()){notify("A scrape is already running",true);return;}
    char* base=SDL_GetBasePath();
    const auto helper=ScrapeJob::resolveExecutable(base?base:".");
    SDL_free(base);
    std::vector<std::string> arguments{apply?"--apply-title":"--find-title",value};
    for(const auto& root:themeAssetContext().roots)
        if(!root.empty())arguments.insert(arguments.end(),{"--cover-root",root.string()});
    for(const auto& asset:themeAssetContext().overrides)
        arguments.insert(arguments.end(),{"--cover-asset",asset.first+"="+asset.second.string()});
    if(const auto font=activeThemeFont();!font.empty())arguments.insert(arguments.end(),{"--cover-font",font});
    const bool started=scrapeJob_.start(helper,systemsConfigPath_,scrapeTitleSystem_,true,scrapeTitleRom_,false,arguments);
    if(!started && !apply){textEntry_.showError(tr(scrapeJob_.message().c_str()));return;}
    if(!apply)textEntry_.close();
    scrapeTitleSearching_=started && !apply;
    utility_=Utility::None;
    optionsMenu_.showScrape(scrapeJob_.message());
    if(!started)optionsMenu_.updateScrape(scrapeJob_.message(),false);
}
