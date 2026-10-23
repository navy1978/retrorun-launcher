#include "Application.h"
#include "platform/GameFileInfo.h"
#include "library/RomScanner.h"
#include "i18n/Messages.h"
#include <algorithm>
#include <limits>
#include <ctime>

void Application::openStatePicker(const System& system,const Game& game,const CoreSelection& result){
    stateSlots_=result.states;statePickerGame_=std::make_pair(system,game);
    std::vector<std::string> rows;int selected=0;
    for(const auto& slot:stateSlots_){
        if(slot.slot==result.recommendedSlot)selected=static_cast<int>(rows.size());
        rows.push_back(std::string(tr("Slot"))+" "+std::to_string(slot.slot));
    }
    rows.push_back(tr("Start new game"));utility_=Utility::SaveStates;
    optionsMenu_.openUtility(tr("SAVED STATES"),std::move(rows));optionsMenu_.setUtilitySelection(selected);updateStatePreview();
}
void Application::updateStatePreview(){
    const auto selected=static_cast<std::size_t>(optionsMenu_.utilitySelection());
    if(selected>=stateSlots_.size()){
        optionsMenu_.setUtilityPreview({},tr("Start without loading a state"),false);return;
    }
    const auto& slot=stateSlots_[selected];std::string when=tr("Unavailable");
    if(slot.timestamp<=static_cast<std::uint64_t>(std::numeric_limits<std::time_t>::max())){
        const auto time=static_cast<std::time_t>(slot.timestamp);std::tm local{};
        if(localtime_r(&time,&local))when=displayDate(local,settings_.dateFormat)+" "+displayTime(local,settings_.clock24Hour);
    }
    optionsMenu_.setUtilityPreview(slot.preview,std::move(when));
}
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
    achievementReturnToActivity_=false;achievementActivityPending_=!settings;
    utility_=settings?Utility::AchievementsSettings:Utility::Achievements;
    startAchievementAccount("achievements-status");
}
void Application::openCoreSelection(bool refresh){
    if(!refresh){
        coreSelectionSystem_.clear();coreSelectionRom_.clear();
        if(navigation_.section()==Navigation::Section::Systems && view_==View::Systems){
            if(const auto* system=systemList_.selectedSystem())coreSelectionSystem_=system->name;
        }else{
            const auto target=contextGame();
            if(target.first && target.second){coreSelectionSystem_=target.first->name;coreSelectionRom_=target.second->path;}
        }
    }
    if(coreSelectionSystem_.empty())return;
    utility_=Utility::CoreSelection;coreChoices_.clear();
    const std::string title=tr(coreSelectionRom_.empty()?"SYSTEM CORE":"GAME CORE");
    try{
        const CoreServiceClient service(coreServiceExecutable_,systemsConfigPath_,configDirectory_/"retrorun-profiles.xml");
        auto result=service.query("list",coreSelectionSystem_,coreSelectionRom_);
        coreChoices_=std::move(result.choices);
        std::vector<std::string> rows;int active=-1;
        for(std::size_t i=0;i<coreChoices_.size();++i){
            const auto& choice=coreChoices_[i];
            rows.push_back(choice.source=="default"?tr(choice.label.c_str()):choice.label+" — "+tr(choice.source=="system"?"Stable":"User override"));
            if(choice.active)active=static_cast<int>(i);
        }
        optionsMenu_.openUtility(title,std::move(rows));optionsMenu_.setUtilityActive(active);
        if(active>=0)optionsMenu_.setUtilitySelection(active);
        if(!result.warning.empty())notify(result.warning,true);
    }catch(const std::exception& error){optionsMenu_.openUtility(title,{tr(error.what())},false);}
}
void Application::openRetroRunSettings(bool refresh){
    if(!refresh){
        coreSelectionSystem_.clear();coreSelectionRom_.clear();
        if(navigation_.section()==Navigation::Section::Systems && view_==View::Systems){
            if(const auto* system=systemList_.selectedSystem())coreSelectionSystem_=system->name;
        }else{
            const auto target=contextGame();
            if(target.first && target.second){coreSelectionSystem_=target.first->name;coreSelectionRom_=target.second->path;}
        }
    }
    if(coreSelectionSystem_.empty())return;
    utility_=Utility::RetroRunSettings;runtimeSettings_.clear();coreSettings_.clear();
    try{
        const CoreServiceClient service(coreServiceExecutable_,systemsConfigPath_,configDirectory_/"retrorun-profiles.xml");
        auto result=service.query("list",coreSelectionSystem_,coreSelectionRom_);
        for(auto& setting:result.settings)(setting.group=="core"?coreSettings_:runtimeSettings_).push_back(std::move(setting));
        std::vector<std::string> rows{tr("Core"),tr("Core options")},values{"",""};std::vector<bool> active{false,false};
        for(const auto& setting:runtimeSettings_){
            rows.push_back(tr(setting.label.c_str()));
            values.push_back(tr(setting.overridden?setting.display.c_str():"Auto"));active.push_back(setting.overridden && setting.positive);
        }
        rows.push_back(tr(coreSelectionRom_.empty()?"Reset system overrides":"Use system settings"));
        optionsMenu_.openUtility(tr(coreSelectionRom_.empty()?"ADVANCED SYSTEM OPTIONS":"ADVANCED GAME OPTIONS"),std::move(rows));
        optionsMenu_.setUtilityValues(std::move(values),std::move(active));
        if(!result.warning.empty())notify(result.warning,true);
    }catch(const std::exception& error){optionsMenu_.openUtility(tr("ADVANCED OPTIONS"),{tr(error.what())},false);}
}
void Application::openCoreOptions(){
    try{
        const CoreServiceClient service(coreServiceExecutable_,systemsConfigPath_,configDirectory_/"retrorun-profiles.xml");
        auto result=service.query("list",coreSelectionSystem_,coreSelectionRom_);coreSettings_.clear();
        for(auto& setting:result.settings)if(setting.group=="core")coreSettings_.push_back(std::move(setting));
        std::vector<std::string> rows,values;std::vector<bool> active;
        for(const auto& setting:coreSettings_){rows.push_back(tr(setting.label.c_str()));values.push_back(tr(setting.overridden?setting.display.c_str():"Auto"));active.push_back(setting.overridden && setting.positive);}
        if(rows.empty())rows.push_back(tr("No verified options for this core build"));
        utility_=Utility::CoreOptions;optionsMenu_.openUtility(tr("CORE OPTIONS"),std::move(rows),!coreSettings_.empty());optionsMenu_.setUtilityValues(std::move(values),std::move(active));
    }catch(const std::exception& error){notify(error.what(),true);}
}
void Application::openRuntimeSetting(){
    const CoreServiceClient service(coreServiceExecutable_,systemsConfigPath_,configDirectory_/"retrorun-profiles.xml");
    try{
        auto result=service.query("list",coreSelectionSystem_,coreSelectionRom_);
        const auto found=std::find_if(result.settings.begin(),result.settings.end(),[&](const RuntimeSetting& s){return s.key==runtimeSettingKey_;});
        if(found==result.settings.end())throw std::runtime_error("Runtime setting unavailable");
        runtimeChoices_=found->choices;runtimeSettingLabel_=found->label;utility_=Utility::RuntimeSetting;
        std::vector<std::string> rows;int active=-1;
        for(std::size_t i=0;i<runtimeChoices_.size();++i){rows.push_back(tr(runtimeChoices_[i].label.c_str()));if(runtimeChoices_[i].active)active=static_cast<int>(i);}
        optionsMenu_.openUtility(tr(runtimeSettingLabel_.c_str()),std::move(rows));optionsMenu_.setUtilityActive(active);if(active>=0)optionsMenu_.setUtilitySelection(active);
    }catch(const std::exception& error){notify(error.what(),true);}
}
void Application::handleUtilityRequest(OptionsMenu::Request request){
    if(handleAchievementAction(request))return;
    if(handlePlatformUtility(request))return;
    using Request=OptionsMenu::Request;
    const auto selected=static_cast<std::size_t>(optionsMenu_.utilitySelection());
    if(request==Request::OpenAchievementsSettings){openAchievements(true);return;}
    if(request==Request::UtilityBack){
        if(utility_==Utility::Search){serviceJob_.stop();utility_=Utility::None;optionsMenu_.close();return;}
        if(utility_==Utility::RuntimeSetting && runtimeSettingIsCore_)openCoreOptions();
        else if(utility_==Utility::CoreSelection || utility_==Utility::RuntimeSetting || utility_==Utility::CoreOptions)openRetroRunSettings(true);
        else if(utility_==Utility::RetroRunSettings){utility_=Utility::None;openContextMenu();}
        else if(utility_==Utility::Folder){
            if(storageFolder_==storageRoot_)openFileManager();else{storageFolder_=storageFolder_.parent_path();showStorageFolder();}
        }else if(utility_==Utility::File)showStorageFolder();
        else if(utility_==Utility::CleanupResult || utility_==Utility::Cleaning){macCleanup_.cancel();openScripts();}
        else if(utility_==Utility::AchievementsSettings){utility_=Utility::None;optionsMenu_.openSettings(settings_.language,6);}
        else {utility_=Utility::None;optionsMenu_.close();}
        return;
    }
    if(request==Request::ConfirmUtility && utility_==Utility::Scripts){
        std::vector<std::filesystem::path> roots;for(const auto& item:storageRoots_)roots.push_back(item.path);
        macCleanup_.begin(std::move(roots));utility_=Utility::Cleaning;cleanupRemoved_=cleanupSkipped_=0;cleanupPolled_=0;
        optionsMenu_.openUtility(tr("CLEANING MACOS FILES"),{tr("Please wait...")},false);return;
    }
    if(request==Request::ConfirmUtility && utility_==Utility::RetroRunSettings){
        try{
            const CoreServiceClient service(coreServiceExecutable_,systemsConfigPath_,configDirectory_/"retrorun-profiles.xml");
            service.query("reset-profile",coreSelectionSystem_,coreSelectionRom_);openRetroRunSettings(true);notify("RetroRun settings saved");
        }catch(const std::exception& error){notify(error.what(),true);}
        return;
    }
    if(request!=Request::UtilitySelect)return;
    if(utility_==Utility::SaveStates){
        if(!statePickerGame_)return;
        const int slot=selected<stateSlots_.size()?stateSlots_[selected].slot:0;
        const auto target=*statePickerGame_;optionsMenu_.close();utility_=Utility::None;
        launchGame(target.first,target.second,false,slot);return;
    }
    if(utility_==Utility::Search){selectSearchResult();return;}
    if(utility_==Utility::RetroRunSettings){
        if(selected==0)openCoreSelection(true);
        else if(selected==1)openCoreOptions();
        else if(selected<=runtimeSettings_.size()+1){runtimeSettingKey_=runtimeSettings_[selected-2].key;runtimeSettingIsCore_=false;openRuntimeSetting();}
        else optionsMenu_.confirmUtility(tr(coreSelectionRom_.empty()?"RESET SYSTEM OVERRIDES?":"USE SYSTEM SETTINGS?"));
        return;
    }
    if(utility_==Utility::CoreOptions){
        if(selected<coreSettings_.size()){runtimeSettingKey_=coreSettings_[selected].key;runtimeSettingIsCore_=true;openRuntimeSetting();}
        return;
    }
    if(utility_==Utility::RuntimeSetting){
        if(selected>=runtimeChoices_.size())return;
        try{
            const CoreServiceClient service(coreServiceExecutable_,systemsConfigPath_,configDirectory_/"retrorun-profiles.xml");
            service.query("set-setting",coreSelectionSystem_,coreSelectionRom_,{},runtimeSettingKey_,runtimeChoices_[selected].value);
            openRuntimeSetting();notify("RetroRun settings saved");
        }catch(const std::exception& error){notify(error.what(),true);}
        return;
    }
    if(utility_==Utility::CoreSelection){
        if(selected>=coreChoices_.size())return;
        try{
            const CoreServiceClient service(coreServiceExecutable_,systemsConfigPath_,configDirectory_/"retrorun-profiles.xml");
            service.query("set",coreSelectionSystem_,coreSelectionRom_,coreChoices_[selected]);
            openCoreSelection(true);notify("Core selection saved");
        }catch(const std::exception& error){notify(error.what(),true);}
        return;
    }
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
    updateDiagnostics(now);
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
