#include "Application.h"
#include "platform/GameFileInfo.h"
#include "library/RomScanner.h"
#include "i18n/Messages.h"
#include <algorithm>

void Application::prepareStorageRoots(){
    storageRoots_.clear();
    for(const auto& system:configuredSystems_){
        std::error_code error;const auto path=std::filesystem::canonical(RomScanner::resolveRomPath(system,configDirectory_),error);
        if(error || !std::filesystem::is_directory(path,error) || error)continue;
        if(std::none_of(storageRoots_.begin(),storageRoots_.end(),[&](const StorageEntry& item){return item.path==path;}))
            storageRoots_.push_back({path,system.fullName.empty()?system.name:system.fullName,true});
    }
    if(storageRoots_.size()>1){
        const auto common=storageRoots_.front().path.parent_path();
        if(common!=common.root_path() && std::all_of(storageRoots_.begin(),storageRoots_.end(),[&](const StorageEntry& item){return item.path.parent_path()==common;}))
            storageRoots_.insert(storageRoots_.begin(),{common,tr("Game storage"),true});
    }
}
void Application::openScripts(){
    prepareStorageRoots();utility_=Utility::Scripts;
    optionsMenu_.openUtility(tr("SCRIPTS"),{tr("Remove macOS metadata files")});
}
void Application::openFileManager(){
    prepareStorageRoots();utility_=Utility::Roots;
    std::vector<std::string> names;for(const auto& item:storageRoots_)names.push_back(item.name);
    optionsMenu_.openUtility(tr("FILE MANAGER"),names.empty()?std::vector<std::string>{tr("No storage folders available")}:names,!names.empty());
}
void Application::showStorageFolder(){
    utility_=Utility::Folder;storageListing_=listStorageDirectory(storageRoot_,storageFolder_);
    std::vector<std::string> names;
    for(const auto& item:storageListing_.entries)names.push_back((item.directory?"[DIR] ":"")+item.name);
    const bool selectable=!names.empty();
    if(names.empty())names.push_back(tr(storageListing_.error.empty()?"Empty folder":storageListing_.error.c_str()));
    optionsMenu_.openUtility(storageFolder_.filename().string()+(storageListing_.partial?" (512+)":""),std::move(names),selectable);
}
void Application::openAchievements(bool settings){
    utility_=settings?Utility::AchievementsSettings:Utility::Achievements;
    // The pinned RetroRun owns rcheevos/authentication. It currently exposes no
    // persistent progress feed for the launcher; never invent progress or tokens.
    optionsMenu_.openUtility(tr("RETROACHIEVEMENTS"),settings?
        std::vector<std::string>{tr("Configuration is currently in RetroRun."),tr("Launcher account setup is not available yet.")}:
        std::vector<std::string>{tr("Achievements are handled by RetroRun."),tr("Launcher progress sync is not available yet.")},false);
}
void Application::handleUtilityRequest(OptionsMenu::Request request){
    using Request=OptionsMenu::Request;
    const auto selected=static_cast<std::size_t>(optionsMenu_.utilitySelection());
    if(request==Request::OpenAchievementsSettings){openAchievements(true);return;}
    if(request==Request::UtilityBack){
        if(utility_==Utility::Folder){
            if(storageFolder_==storageRoot_)openFileManager();else{storageFolder_=storageFolder_.parent_path();showStorageFolder();}
        }else if(utility_==Utility::File)showStorageFolder();
        else if(utility_==Utility::CleanupResult || utility_==Utility::Cleaning){macCleanup_.cancel();openScripts();}
        else if(utility_==Utility::AchievementsSettings){utility_=Utility::None;optionsMenu_.openSettings(settings_.language);}
        else {utility_=Utility::None;optionsMenu_.close();}
        return;
    }
    if(request==Request::ConfirmUtility && utility_==Utility::Scripts){
        std::vector<std::filesystem::path> roots;for(const auto& item:storageRoots_)roots.push_back(item.path);
        macCleanup_.begin(std::move(roots));utility_=Utility::Cleaning;cleanupRemoved_=cleanupSkipped_=0;cleanupPolled_=0;
        optionsMenu_.openUtility(tr("CLEANING MACOS FILES"),{tr("Please wait...")},false);return;
    }
    if(request!=Request::UtilitySelect)return;
    if(utility_==Utility::Scripts){optionsMenu_.confirmUtility(tr("REMOVE MACOS METADATA FILES?"));return;}
    if(utility_==Utility::Roots && selected<storageRoots_.size()){
        storageRoot_=storageFolder_=storageRoots_[selected].path;showStorageFolder();
    }else if(utility_==Utility::Folder && selected<storageListing_.entries.size()){
        const auto item=storageListing_.entries[selected];
        if(item.directory){storageFolder_=item.path;showStorageFolder();}
        else {
            const auto info=readGameFileInfo(item.path);utility_=Utility::File;
            optionsMenu_.openUtility(tr("FILE DETAILS"),{info.filename,tr("Format")+std::string(": ")+info.format,
                tr("File size")+std::string(": ")+(info.bytes?std::to_string(*info.bytes)+" B":tr("Unavailable")),item.path.string()},false);
        }
    }
}
void Application::updateUtilities(Uint32 now){
    if(utility_!=Utility::Cleaning || !optionsMenu_.isOpen())return;
    idle_.reset(now);
    macCleanup_.tick();
    if(macCleanup_.running() && now-cleanupPolled_<100)return;
    if(!macCleanup_.running() || macCleanup_.removed()!=cleanupRemoved_ || macCleanup_.skipped()!=cleanupSkipped_){
        cleanupRemoved_=macCleanup_.removed();cleanupSkipped_=macCleanup_.skipped();
        optionsMenu_.openUtility(tr(macCleanup_.running()?"CLEANING MACOS FILES":"CLEANUP RESULT"),{
            tr("Removed: ")+std::to_string(cleanupRemoved_),tr("Skipped: ")+std::to_string(cleanupSkipped_),
            tr(macCleanup_.partial()?"Partial result":"Only verified macOS metadata is removed.")},false);
        if(!macCleanup_.running())utility_=Utility::CleanupResult;
        redraw_=true;
    }
    cleanupPolled_=now;
}
