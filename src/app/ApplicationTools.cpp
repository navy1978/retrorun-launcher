#include "Application.h"
#include "launch/LaunchFailure.h"
#include "platform/GameFileInfo.h"
#include "library/RomScanner.h"
#include "i18n/Messages.h"
#include <algorithm>
#include <limits>
#include <ctime>
#include <fstream>

void Application::openStatePicker(const System& system,const Game& game,const CoreSelection& result){
    stateSlots_=result.states;
    std::stable_partition(stateSlots_.begin(),stateSlots_.end(),[](const StateSlot& state){return state.slot==4;});
    statePickerGame_=std::make_pair(system,game);
    std::vector<std::string> rows;int selected=static_cast<int>(stateSlots_.size());
    for(const auto& slot:stateSlots_){
        if(result.recommendedState.empty()?slot.slot==result.recommendedSlot:slot.id==result.recommendedState)selected=static_cast<int>(rows.size());
        std::string label=slot.slot==4?tr("Latest session"):std::string(tr("Slot"))+" "+std::to_string(slot.slot);
        if(!slot.coreLabel.empty())label+=" — "+slot.coreLabel;rows.push_back(std::move(label));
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
    if(!slot.coreLabel.empty())when+=" · "+slot.coreLabel;
    when+=" · "+std::string(tr(slot.compatibility=="compatible"?"Compatible":slot.compatibility=="incompatible"?"Incompatible":"Unverified"));
    optionsMenu_.setUtilityPreview(slot.preview,std::move(when));
}
void Application::restoreStatePicker(){
    if(!statePickerGame_)return;
    const auto selection=pendingStateSelection_;CoreSelection slots;slots.states=stateSlots_;
    openStatePicker(statePickerGame_->first,statePickerGame_->second,slots);
    optionsMenu_.setUtilitySelection(selection);updateStatePreview();
}
void Application::openStateActions(){
    const auto index=optionsMenu_.utilitySelection();
    if(index<0 || static_cast<std::size_t>(index)>=stateSlots_.size())return;
    pendingStateSelection_=index;utility_=Utility::StateActions;
    optionsMenu_.openUtility(tr("SAVED STATE"),{tr("Resume"),tr("Saved-state information")});
}
void Application::prepareStorageRoots(){
    if(!gameStorages_.empty()){
        storageRoots_.clear();
        for(const auto& card:gameStorages_)storageRoots_.push_back({card.volumeRoot.empty()?card.root:card.volumeRoot,std::string(tr(card.label.c_str()))+(card.readOnly?std::string(" · ")+tr("Read-only"):""),true});
        return;
    }
    std::vector<StorageEntry> candidates;
    for(const auto& system:configuredSystems_)
        candidates.push_back({RomScanner::resolveRomPath(system,configDirectory_),system.fullName.empty()?system.name:system.fullName,true});
    storageRoots_=discoverStorageRoots(candidates);
    for(auto& root:storageRoots_)if(root.name.empty())root.name=tr("Game storage");
}
void Application::openScripts(){
    if(utility_!=Utility::ScriptBusy && utility_!=Utility::ScriptResult && utility_!=Utility::ScriptConfirm && utility_!=Utility::CleanupResult && utility_!=Utility::Cleaning){scriptMenuSelection_=0;scriptReturnId_.clear();}
    prepareStorageRoots();utility_=Utility::Scripts;
    scriptListingRoots_=storageRoots_;if(scriptListingRoots_.empty())scriptListingRoots_.push_back({configDirectory_,"",true});
    scriptListingRoot_=0;scriptBundles_.clear();scriptDirectory_.clear();scriptRoot_=scriptListingRoots_.front().path;
    startScriptRequest("scripts-list");
}
void Application::openFileManager(){
    prepareStorageRoots();utility_=Utility::Roots;fileManagerDirect_=false;
    if(!storageRoots_.empty() && (storageRoots_.size()==1 || std::all_of(storageRoots_.begin()+1,storageRoots_.end(),[&](const auto& item){
        const auto relative=item.path.lexically_relative(storageRoots_.front().path);return !relative.empty() && *relative.begin()!="..";
    }))){
        fileManagerDirect_=true;storageRoot_=storageFolder_=storageRoots_.front().path;
        fileReturnSelection_=fileFolderSelection_[storageFolder_.string()];showStorageFolder();return;
    }
    std::vector<std::string> names;for(const auto& item:storageRoots_)names.push_back(item.name);
    optionsMenu_.openUtility(tr("FILE MANAGER"),names.empty()?std::vector<std::string>{tr("No storage folders available")}:names,!names.empty());
    optionsMenu_.setUtilityFullScreen();
}
void Application::showStorageFolder(){
    utility_=Utility::Folder;fileMarked_.clear();
    startFileRequest("files-list",storageFolder_);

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
            if(choice.source=="default" && choice.active && !result.path.empty()){
                const auto resolved=std::find_if(coreChoices_.begin(),coreChoices_.end(),[&](const CoreChoice& item){return item.core==result.path.filename().string();});
                rows.back()+=" — "+(resolved!=coreChoices_.end()?resolved->label:result.path.filename().string());
            }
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
    utility_=Utility::RetroRunSettings;runtimeSettings_.clear();coreSettings_.clear();inputSettings_.clear();
    try{
        const CoreServiceClient service(coreServiceExecutable_,systemsConfigPath_,configDirectory_/"retrorun-profiles.xml");
        auto result=service.query("list",coreSelectionSystem_,coreSelectionRom_);
        for(auto& setting:result.settings)(setting.group=="core"?coreSettings_:setting.key.rfind("retrorun_mapping_button_",0)==0?inputSettings_:runtimeSettings_).push_back(std::move(setting));
        std::vector<std::string> rows{tr("Core"),tr("Core options"),tr("Button mappings")},values{"","",""};std::vector<bool> active{false,false,false};
        std::vector<std::string> descriptions{tr("Choose the emulator core. Available choices depend on the system; save states may not be compatible between cores."),tr("Configure options supplied by the selected core. Graphics options are grouped by the active plugin where supported."),tr("Assign physical buttons to emulated controls. These mappings are separate from the core’s controller-type settings.")};
        for(const auto& setting:runtimeSettings_){
            rows.push_back(tr(setting.label.c_str()));descriptions.push_back(tr(setting.description.c_str()));
            values.push_back(tr(setting.overridden?setting.display.c_str():"Auto"));active.push_back(setting.overridden && setting.positive);
        }
        rows.push_back(tr(coreSelectionRom_.empty()?"Reset system overrides":"Use system settings"));
        descriptions.push_back(tr("Removes overrides at this level and restores inherited settings. Game saves and ROM files are not deleted."));
        optionsMenu_.openUtility(tr(coreSelectionRom_.empty()?"ADVANCED SYSTEM OPTIONS":"ADVANCED GAME OPTIONS"),std::move(rows));
        optionsMenu_.setUtilityValues(std::move(values),std::move(active));optionsMenu_.setUtilityDescriptions(std::move(descriptions));
        if(!result.warning.empty())notify(result.warning,true);
    }catch(const std::exception& error){optionsMenu_.openUtility(tr("ADVANCED OPTIONS"),{tr(error.what())},false);}
}
void Application::showForcedExit(){
    notify(tr("App closed by emergency shortcut."));
}
void Application::showGameError(int code, bool isPort){
    utility_=Utility::LaunchError;
    const char* message = launchFailureMessage(code);
    if (isPort) {
        if (code == 126 || code == 127) message = "The port could not be started.";
        else if (code < 0) message = "The port stopped unexpectedly.";
        else message = "The port stopped with an error.";
    }
    std::string body=tr(message);body+="\n\n";
    body+=tr(code<0?"Signal: ":"Exit code: ");body+=std::to_string(code<0?-code:code);
    body+="\n\n";body+=tr("See Tools > Logs for details.");
    optionsMenu_.openUtilityText(tr(isPort ? "PORT ERROR" : "GAME ERROR"),body);redraw_=true;
}
namespace {
std::string optionRenderer(const std::string& key,const std::string& label){
    if(key=="parallel-n64-gfxplugin-accuracy" || label.find("(Glide64)")!=std::string::npos)return "glide64";
    if(label.find("(Angrylion)")!=std::string::npos)return "angrylion";
    if(key.rfind("mupen64plus-",0)==0){
        const auto suffix=key.substr(12);
        for(const auto* prefix:{"Enable","tx","ThreadedRenderer","FrameDuping","BackgroundMode","FXAA","MultiSampling","CorrectTexrectCoords","HybridFilter","43screensize","169screensize","aspect","BilinearMode","Dithering","RDRAMImage"})
            if(suffix.rfind(prefix,0)==0)return "gliden64";
    }
    for(const auto* renderer:{"rice","gliden64","glide64","gln64","gles2n64","angrylion","parallel"})
        if(key.find(std::string("-")+renderer+"-")!=std::string::npos)return renderer;
    return {};
}
std::string optionCategory(const RuntimeSetting& setting){
    if(!setting.category.empty())return setting.category;
    auto text=setting.key+" "+setting.label;
    for(auto& c:text)if(c>='A' && c<='Z')c+= 'a'-'A';
    const auto contains=[&](std::initializer_list<const char*> words){for(auto word:words)if(text.find(word)!=std::string::npos)return true;return false;};
    if(contains({"audio","sound","volume","sample rate","reverb"}))return "Audio";
    if(contains({"controller","joypad","input","button","mouse","analog","deadzone","rumble","lightgun"}))return "Controllers";
    if(contains({"video","graphic","render","palette","aspect","resolution","shader","texture","sprite","filter","scanline","overscan","interlac","color"}))return "Video";
    if(contains({"cpu","clock","frameskip","frame skip","thread","dynarec","performance"}))return "Performance";
    return "General";
}

}
void Application::openCoreOptions(bool restore){
    if(!restore){coreOptionGroup_.clear();coreGroupSelection_=0;}
    try{
        const CoreServiceClient service(coreServiceExecutable_,systemsConfigPath_,configDirectory_/"retrorun-profiles.xml");
        auto result=service.query("list",coreSelectionSystem_,coreSelectionRom_);
        std::string renderer,rendererDisplay;coreGraphicsKey_.clear();
        for(const auto& setting:result.settings)
            if(setting.group=="core" && (setting.key=="parallel-n64-gfxplugin" || setting.key=="mupen64plus-rdp-plugin")){renderer=setting.value;rendererDisplay=setting.display;coreGraphicsKey_=setting.key;}
        const bool pluginGrouped=!renderer.empty();
        coreSettings_.clear();coreOptionGroups_.clear();
        for(auto& setting:result.settings)if(setting.group=="core"){
            if(pluginGrouped && setting.key==coreGraphicsKey_)continue;
            const auto owner=optionRenderer(setting.key,setting.label);
            if(pluginGrouped && renderer!="auto" && !owner.empty() && owner!=renderer)continue;
            std::string group=pluginGrouped?(owner.empty()?"General":owner):optionCategory(setting);
            if(pluginGrouped && owner.empty()){
                const auto& key=setting.key;
                if(key.find("-aleck64-")!=std::string::npos)group="Aleck64";
                else if(key.find("-astick-")!=std::string::npos || key.find("-mouse-")!=std::string::npos || key.find("-pak")!=std::string::npos || key.find("-alt-map")!=std::string::npos)group="Controllers";
                else if(key.find("-audio")!=std::string::npos || key.find("-enhanced-hle-audio")!=std::string::npos || key.find("-send_allist")!=std::string::npos)group="Audio";
                else if(key=="parallel-n64-screensize" || key=="parallel-n64-aspectratiohint")group=renderer;
            }
            if(std::find(coreOptionGroups_.begin(),coreOptionGroups_.end(),group)==coreOptionGroups_.end())coreOptionGroups_.push_back(group);
            if(group==coreOptionGroup_)coreSettings_.push_back(std::move(setting));
        }
        std::vector<std::string> rows,values,descriptions;std::vector<bool> active;
        if(coreOptionGroup_.empty()){
            if(pluginGrouped){rows.push_back(tr("GFX Plugin"));values.push_back(rendererDisplay);active.push_back(false);}
            for(const auto& group:coreOptionGroups_){
                const std::string label=group=="rice"?"Rice":group=="gliden64"?"GLideN64":group=="glide64"?"Glide64":group=="gln64" || group=="gles2n64"?"glN64":group=="angrylion"?"Angrylion":group=="parallel"?"ParaLLEl":tr(group.c_str());
                rows.push_back(label);values.emplace_back();active.push_back(false);
            }
        }else for(const auto& setting:coreSettings_){rows.push_back(tr(setting.label.c_str()));values.push_back(tr(setting.display.c_str()));active.push_back(setting.overridden && setting.positive);descriptions.push_back(tr(setting.description.c_str()));}
        const bool selectable=!rows.empty();
        if(rows.empty())rows.push_back(tr("No verified options for this core build"));
        utility_=Utility::CoreOptions;optionsMenu_.openUtility(tr("CORE OPTIONS"),std::move(rows),selectable);optionsMenu_.setUtilityValues(std::move(values),std::move(active));optionsMenu_.setUtilityDescriptions(std::move(descriptions));
        if(restore){
            int selection=coreGroupSelection_;
            if(!coreOptionGroup_.empty()){
                const auto found=std::find_if(coreSettings_.begin(),coreSettings_.end(),[&](const RuntimeSetting& setting){return setting.key==runtimeSettingKey_;});
                selection=found==coreSettings_.end()?0:static_cast<int>(found-coreSettings_.begin());
            }
            optionsMenu_.setUtilitySelection(selection);
        }
    }catch(const std::exception& error){notify(error.what(),true);}
}
void Application::openInputOptions(){
    utility_=Utility::InputOptions;
    std::vector<std::string> rows,values,descriptions;std::vector<bool> active;
    for(const auto& setting:inputSettings_){rows.push_back(tr(setting.label.c_str()));values.push_back(tr(setting.overridden?setting.display.c_str():"Auto"));active.push_back(setting.overridden && setting.positive);descriptions.push_back(tr(setting.description.c_str()));}
    optionsMenu_.openUtility(tr("BUTTON MAPPINGS"),std::move(rows),!inputSettings_.empty());optionsMenu_.setUtilityValues(std::move(values),std::move(active));optionsMenu_.setUtilityDescriptions(std::move(descriptions));
}
void Application::openRuntimeSetting(){
    const CoreServiceClient service(coreServiceExecutable_,systemsConfigPath_,configDirectory_/"retrorun-profiles.xml");
    try{
        auto result=service.query("list",coreSelectionSystem_,coreSelectionRom_);
        const auto found=std::find_if(result.settings.begin(),result.settings.end(),[&](const RuntimeSetting& s){return s.key==runtimeSettingKey_;});
        if(found==result.settings.end())throw std::runtime_error("Runtime setting unavailable");
        const auto description=found->description;runtimeChoices_=found->choices;runtimeSettingLabel_=found->label;utility_=Utility::RuntimeSetting;
        std::vector<std::string> rows;int active=-1;
        for(std::size_t i=0;i<runtimeChoices_.size();++i){
            const auto& choice=runtimeChoices_[i];rows.push_back(tr(choice.label.c_str()));
            const auto effective=!choice.display.empty()?choice.display:choice.active?found->display:std::string{};
            if(choice.value=="inherit" && !effective.empty())rows.back()+=" — "+std::string(tr(effective.c_str()));
            if(choice.active)active=static_cast<int>(i);
        }
        optionsMenu_.openUtility(tr(runtimeSettingLabel_.c_str()),std::move(rows));optionsMenu_.setUtilityHelp(tr(description.c_str()));optionsMenu_.setUtilityActive(active);if(active>=0)optionsMenu_.setUtilitySelection(active);
    }catch(const std::exception& error){notify(error.what(),true);}
}
void Application::handleUtilityRequest(OptionsMenu::Request request){
    if(handleFirmwareRequest(request))return;
    if(handleActivityActions(request))return;
    if(handleStorageUtility(request))return;
    if(handleScriptUtility(request))return;
    if(handleArchiveUtility(request))return;
    if(handleMediaUtility(request))return;
    if(handleManualUtility(request))return;
    if(handlePortsUtility(request))return;
    if(handleDemoSceneUtility(request))return;
    if(handleFreeGamesUtility(request))return;
    if(handleEmulatorTestsUtility(request))return;
    if(handleBackupUtility(request))return;
    if(handleFileUtility(request))return;
    if(handleAchievementAction(request))return;
    if(handleNativeThemeUtility(request))return;
    if(handlePlatformUtility(request))return;
    using Request=OptionsMenu::Request;
    const auto selected=static_cast<std::size_t>(optionsMenu_.utilitySelection());
    if(request==Request::OpenAchievementsSettings){openAchievements(true);return;}
    if(request==Request::UtilityBack){
        if(utility_==Utility::StateCompatibilityPrompt || utility_==Utility::StateActions || utility_==Utility::StateInfo){restoreStatePicker();return;}
        if(utility_==Utility::Search){serviceJob_.stop();utility_=Utility::None;optionsMenu_.close();return;}
        if(utility_==Utility::RuntimeSetting && runtimeSettingIsInput_){openInputOptions();optionsMenu_.setUtilitySelection(runtimeReturnSelection_);}
        else if(utility_==Utility::RuntimeSetting && runtimeSettingIsCore_)openCoreOptions(true);
        else if(utility_==Utility::CoreOptions && !coreOptionGroup_.empty()){coreOptionGroup_.clear();openCoreOptions(true);}
        else if(utility_==Utility::RuntimeSetting){openRetroRunSettings(true);optionsMenu_.setUtilitySelection(runtimeReturnSelection_);}
        else if(utility_==Utility::CoreSelection || utility_==Utility::RuntimeSetting || utility_==Utility::CoreOptions || utility_==Utility::InputOptions)openRetroRunSettings(true);
        else if(utility_==Utility::RetroRunSettings){utility_=Utility::None;openContextMenu();}
        else if(utility_==Utility::Folder){
            if(storageFolder_==storageRoot_){if(fileManagerDirect_){utility_=Utility::None;optionsMenu_.close();}else openFileManager();}else{fileSelected_=storageFolder_;storageFolder_=storageFolder_.parent_path();fileReturnSelection_=fileFolderSelection_[storageFolder_.string()];showStorageFolder();}
        }else if(utility_==Utility::File)showStorageFolder();
        else if(utility_==Utility::CleanupResult || utility_==Utility::Cleaning){macCleanup_.cancel();openScripts();}
        else if(utility_==Utility::AchievementsSettings){utility_=Utility::None;optionsMenu_.openSettings(settings_.language,6);}
        else {utility_=Utility::None;optionsMenu_.close();}
        return;
    }
    if(request==Request::ConfirmUtility && utility_==Utility::StateCompatibilityPrompt){
        if(!statePickerGame_)return;const auto target=*statePickerGame_;const int slot=pendingResumeSlot_;
        optionsMenu_.close();utility_=Utility::None;launchGame(target.first,target.second,false,slot,pendingResumeState_);return;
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
    if(utility_==Utility::StateActions){
        if(selected==1 && pendingStateSelection_>=0 && static_cast<std::size_t>(pendingStateSelection_)<stateSlots_.size()){
            const auto& state=stateSlots_[pendingStateSelection_];utility_=Utility::StateInfo;
            optionsMenu_.openUtility(tr("SAVED STATE"),{tr("Core"),tr("Core identity"),tr("Slot"),tr("Status")},false);
            optionsMenu_.setUtilityValues({state.coreLabel,state.coreIdentity.empty()?tr("Unavailable"):state.coreIdentity,
                state.slot==4?tr("Latest session"):std::to_string(state.slot),
                tr(state.compatibility=="compatible"?"Compatible":state.compatibility=="incompatible"?"Incompatible":"Unverified")},{false,false,false,false});return;
        }
        restoreStatePicker();handleUtilityRequest(Request::UtilitySelect);return;
    }
    if(utility_==Utility::SaveStates){
        if(!statePickerGame_)return;
        pendingResumeState_=selected<stateSlots_.size()?stateSlots_[selected].id:"";
        const int slot=selected<stateSlots_.size()?stateSlots_[selected].slot:0;
        if(selected<stateSlots_.size()){
            const auto& state=stateSlots_[selected];
            if(state.compatibility=="incompatible"){notify(tr("Save state is incompatible. Choose another slot or start a new game."),true);return;}
            if(state.compatibility!="compatible"){pendingStateSelection_=static_cast<int>(selected);pendingResumeSlot_=slot;utility_=Utility::StateCompatibilityPrompt;
                optionsMenu_.openUtilityQuestion(tr("UNVERIFIED SAVE STATE"),tr("This older save state cannot be verified. Try loading it?"),tr("Continue"));return;}
        }
        const auto target=*statePickerGame_;optionsMenu_.close();utility_=Utility::None;
        launchGame(target.first,target.second,false,slot,pendingResumeState_);return;
    }
    if(utility_==Utility::Search){selectSearchResult();return;}
    if(utility_==Utility::RetroRunSettings){
        if(selected==0)openCoreSelection(true);
        else if(selected==1)openCoreOptions();
        else if(selected==2)openInputOptions();
        else if(selected<=runtimeSettings_.size()+2){runtimeReturnSelection_=static_cast<int>(selected);runtimeSettingKey_=runtimeSettings_[selected-3].key;runtimeSettingIsCore_=false;runtimeSettingIsInput_=false;openRuntimeSetting();}
        else optionsMenu_.confirmUtility(tr(coreSelectionRom_.empty()?"RESET SYSTEM OVERRIDES?":"USE SYSTEM SETTINGS?"));
        return;
    }
    if(utility_==Utility::InputOptions){
        if(selected<inputSettings_.size()){runtimeReturnSelection_=static_cast<int>(selected);runtimeSettingKey_=inputSettings_[selected].key;runtimeSettingIsInput_=true;runtimeSettingIsCore_=false;openRuntimeSetting();}
        return;
    }
    if(utility_==Utility::CoreOptions){
        if(coreOptionGroup_.empty() && !coreOptionGroups_.empty()){
            coreGroupSelection_=static_cast<int>(selected);
            if(!coreGraphicsKey_.empty() && selected==0){runtimeSettingKey_=coreGraphicsKey_;runtimeSettingIsCore_=true;runtimeSettingIsInput_=false;openRuntimeSetting();return;}
            const auto groupIndex=selected-(coreGraphicsKey_.empty()?0:1);
            if(groupIndex<coreOptionGroups_.size()){coreOptionGroup_=coreOptionGroups_[groupIndex];runtimeSettingKey_.clear();openCoreOptions(true);}return;
        }
        if(selected<coreSettings_.size()){runtimeSettingKey_=coreSettings_[selected].key;runtimeSettingIsCore_=true;runtimeSettingIsInput_=false;openRuntimeSetting();}
        return;
    }
    if(utility_==Utility::RuntimeSetting){
        if(selected>=runtimeChoices_.size())return;
        try{
            const CoreServiceClient service(coreServiceExecutable_,systemsConfigPath_,configDirectory_/"retrorun-profiles.xml");
            service.query("set-setting",coreSelectionSystem_,coreSelectionRom_,{},runtimeSettingKey_,runtimeChoices_[selected].value);
            if(runtimeSettingIsInput_){auto updated=service.query("list",coreSelectionSystem_,coreSelectionRom_);inputSettings_.clear();for(auto& setting:updated.settings)if(setting.key.rfind("retrorun_mapping_button_",0)==0)inputSettings_.push_back(std::move(setting));}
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

namespace {
const std::filesystem::path firmwareWorker="/usr/bin/retrorun-ota";

std::string firmwareMiB(std::uint64_t bytes)
{
    constexpr auto mib=1024u*1024u;
    return std::to_string(bytes/mib+(bytes%mib!=0))+" MiB";
}
}

void Application::startFirmwareJob(std::string operation)
{
    if(firmwareJob_.running())return;
    if(!std::filesystem::exists(firmwareWorker))return;
    const bool preview=std::filesystem::exists(configDirectory_/"ota-preview");
    std::vector<std::string> arguments{operation,preview?"preview":"stable"};
    if(operation!="check")arguments.push_back(firmwareVersion_);
    const bool downloading=operation=="download";
    firmwareOperation_=std::move(operation);
    firmwarePercent_=-1;
    if(!firmwareJob_.start(firmwareWorker,std::move(arguments),{},downloading?3600:120,false,downloading)){
        firmwareError_=firmwareJob_.error();
        firmwareState_="error";
    }
}

void Application::openFirmwareUpdates()
{
    firmwarePrompt_=false;
    if(firmwareState_.empty())startFirmwareJob("check");
    showFirmwareUpdates();
}

void Application::showFirmwareUpdates()
{
    utility_=Utility::FirmwareUpdates;
    const auto title=tr("UPDATES");
    if(firmwareJob_.running()){
        std::string status=tr(firmwareOperation_=="check"?"Checking for updates…":
                              firmwareOperation_=="download"?"Downloading firmware…":"Preparing to restart…");
        if(firmwarePercent_>=0)status+=" "+std::to_string(firmwarePercent_)+"%";
        optionsMenu_.openUtility(title,{status},false);
    }else if(firmwareState_=="ready"){
        optionsMenu_.openUtility(title,{tr("Install and restart"),tr("Later")});
        optionsMenu_.setUtilityIntro(std::string(tr("Update downloaded"))+" · "+firmwareVersion_,1);
        optionsMenu_.setUtilitySelection(1);
    }else if(firmwareState_=="available"){
        const bool fits=firmwareFree_>=firmwareRequired_ && firmwareGamesFree_>=firmwareRemaining_;
        optionsMenu_.openUtility(title,{tr(fits?"Yes, download":"Not enough free space"),tr("Not now"),tr("No, skip this version")});
        optionsMenu_.setUtilityIntro("RetroRunOS "+firmwareVersion_+" · "+tr("Download in background?")+"\n"+
            tr("Download")+" "+firmwareMiB(firmwareBytes_)+" · "+tr("GAMES free")+" "+firmwareMiB(firmwareGamesFree_)+"\n"+
            tr("System required")+" "+firmwareMiB(firmwareRequired_)+" · "+tr("System free")+" "+firmwareMiB(firmwareFree_),3);
        optionsMenu_.setUtilitySelection(1);
    }else{
        const bool preview=std::filesystem::exists(configDirectory_/"ota-preview");
        optionsMenu_.openUtility(title,{tr("Check for updates"),tr(preview?"Channel: Prerelease":"Channel: Stable")});
        if(firmwareState_=="error")optionsMenu_.setUtilityHelp(firmwareError_);
        else if(firmwareState_=="current")optionsMenu_.setUtilityHelp(tr("No newer firmware available."));
        else if(!std::filesystem::exists(firmwareWorker))optionsMenu_.setUtilityHelp(tr("Firmware updater unavailable."));
    }
    redraw_=true;
}

bool Application::handleFirmwareRequest(OptionsMenu::Request request)
{
    if(utility_!=Utility::FirmwareUpdates)return false;
    using R=OptionsMenu::Request;
    if(request==R::UtilityBack){
        firmwareDeferred_=true;
        firmwareReadyPrompt_=false;
        utility_=Utility::None;
        optionsMenu_.close();
        return true;
    }
    if(request!=R::UtilitySelect || firmwareJob_.running())return true;
    const auto row=optionsMenu_.utilitySelection();
    if(firmwareState_=="ready"){
        if(row==0){startFirmwareJob("install");showFirmwareUpdates();}
        else handleFirmwareRequest(R::UtilityBack);
    }else if(firmwareState_=="available"){
        if(row==0){
            startFirmwareJob(firmwareFree_>=firmwareRequired_ && firmwareGamesFree_>=firmwareRemaining_?"download":"check");
            if(firmwareJob_.running() && firmwareOperation_=="download"){
                optionsMenu_.close();
                utility_=Utility::None;
                notify(tr("Downloading firmware…"));
            }else showFirmwareUpdates();
        }
        else {
            if(row==2){
                std::ofstream ignored(configDirectory_/"ota-ignored");
                ignored<<firmwareVersion_<<'\n';
                if(!ignored)notify(tr("Could not save update preference"),true);
            }
            handleFirmwareRequest(R::UtilityBack);
        }
    }else{
        if(row==1){
            auto marker=configDirectory_/"ota-preview";
            std::error_code error;
            if(std::filesystem::exists(marker))std::filesystem::remove(marker,error);
            else {std::ofstream preference(marker);if(!preference)error=std::make_error_code(std::errc::io_error);}
            if(error){notify(tr("Could not save update preference"),true);return true;}
        }
        firmwarePrompt_=false;
        startFirmwareJob("check");
        showFirmwareUpdates();
    }
    return true;
}

void Application::updateFirmware(Uint32 now)
{
    if(firmwareJob_.poll()){
        pugi::xml_document document;
        const bool parsed=document.load_string(firmwareJob_.response().c_str());
        const auto update=document.child("update");
        firmwareState_=parsed && update?update.attribute("state").as_string():"error";
        firmwareError_=update.attribute("message").as_string(firmwareJob_.error().c_str());
        if(firmwareState_=="available" || firmwareState_=="ready"){
            firmwareVersion_=update.attribute("version").as_string();
            firmwareBytes_=update.attribute("size").as_ullong();
            firmwareRequired_=update.attribute("required").as_ullong();
            firmwareFree_=update.attribute("free").as_ullong();
            firmwareRemaining_=update.attribute("remaining").as_ullong();
            firmwareGamesFree_=update.attribute("gamesFree").as_ullong();
            std::string ignored;
            std::ifstream(configDirectory_/"ota-ignored")>>ignored;
            if(firmwareOperation_=="check" && firmwareVersion_!=ignored)firmwarePrompt_=true;
            if(firmwareOperation_=="download" && firmwareState_=="ready")firmwareReadyPrompt_=true;
        }
        if(utility_==Utility::FirmwareUpdates)showFirmwareUpdates();
        else if(firmwareOperation_=="download" && firmwareState_=="error")notify(firmwareError_,true);
    }
    if(utility_==Utility::FirmwareUpdates && firmwareJob_.running() && firmwareJob_.transferTotal()){
        const auto percent=static_cast<int>(100*firmwareJob_.transferred()/firmwareJob_.transferTotal());
        if(percent!=firmwarePercent_){firmwarePercent_=percent;showFirmwareUpdates();}
    }
    if(static_cast<Sint32>(now-nextFirmwareCheck_)>=0 && !firmwareJob_.running() && !displaySleeping_){
        nextFirmwareCheck_=now+60*60*1000;
        if(!displaySleeping_)startFirmwareJob("check");
    }
    if(!firmwareJob_.running() && !displaySleeping_ && !wakeGuard_ && !optionsMenu_.isOpen() &&
       !infoMenu_.isOpen() && !logMenu_.isOpen() && !textEntry_.isOpen() &&
       (firmwareReadyPrompt_ || (firmwarePrompt_ && !firmwareDeferred_))){
        firmwareReadyPrompt_=false;
        firmwarePrompt_=false;
        showFirmwareUpdates();
    }
}
