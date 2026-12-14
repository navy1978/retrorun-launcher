#include "platform/CompanionExecutable.h"
#include "Application.h"
#include "ui/PowerDiagnostics.h"
#include "config/SharedRuntimeConfig.h"
#include "i18n/Messages.h"
#include <algorithm>
#include <pugixml.hpp>

void Application::startAchievementAccount(const std::string& operation,const std::string& secret){
    serviceJob_.stop();serviceOperation_=operation;utility_=Utility::AchievementsSettings;
    optionsMenu_.openUtility(tr("RETROACHIEVEMENTS"),{tr("Please wait...")},false);
    if(operation=="achievements-status"){
        try{achievementConfig_=sharedRuntimeConfiguration(configuredSystems_,configDirectory_);}
        catch(const std::exception& error){optionsMenu_.openUtility(tr("RETROACHIEVEMENTS"),{tr(error.what())},false);return;}
    }
    if(achievementConfig_.empty()){optionsMenu_.openUtility(tr("RETROACHIEVEMENTS"),{tr("RetroRun configuration unavailable")},false);return;}
    std::vector<std::string> args{"--operation",operation,"--config",achievementConfig_.string()};
    if(operation=="achievements-enable" || operation=="achievements-encore")args.insert(args.end(),{"--enabled",(operation=="achievements-encore"?achievementEncore_:achievementEnabled_)?"false":"true"});
    if(!serviceJob_.start(systemServiceExecutable_,std::move(args),secret,30))optionsMenu_.openUtility(tr("RETROACHIEVEMENTS"),{tr(serviceJob_.error().c_str())},false);
}
void Application::showAchievementAccount(){
    utility_=Utility::AchievementsSettings;
    optionsMenu_.openUtility(tr("RETROACHIEVEMENTS"),{tr("Enabled"),tr("Sign in"),tr("Encore mode"),tr("Sign out")});
    optionsMenu_.setUtilityValues({tr(achievementEnabled_?"ON":"OFF"),achievementUsername_,tr(achievementEncore_?"ON":"OFF"),""},{achievementEnabled_,false,achievementEncore_,false});
    if(!achievementConfigured_)optionsMenu_.setUtilitySelection(1);
}
void Application::openControls(const std::string& operation,const std::string& value){
    serviceJob_.stop();serviceOperation_=operation;utility_=Utility::Controls;
    optionsMenu_.openUtility(tr("CONTROLLERS & HOTKEYS"),{tr("Please wait...")},false);
    try{
        const auto config=sharedRuntimeConfiguration(configuredSystems_,configDirectory_);
        std::vector<std::string> arguments{"--operation",operation,"--config",config.string()};
        if(operation=="controls-set")arguments.insert(arguments.end(),{"--key",controlKeys_.at(controlSelected_),"--value",value});
        if(!serviceJob_.start(systemServiceExecutable_,std::move(arguments)))notify(serviceJob_.error(),true);
    }catch(const std::exception& error){optionsMenu_.openUtility(tr("CONTROLLERS & HOTKEYS"),{tr(error.what())},false);}
}
void Application::openClock(const std::string& operation){
    serviceJob_.stop();serviceOperation_=operation;utility_=Utility::ClockSettings;
    std::vector<std::string> arguments{"--operation",operation};
    if(operation=="clock-auto")arguments.insert(arguments.end(),{"--enabled",clockAutomatic_?"false":"true"});
    if(operation=="clock-set")arguments.insert(arguments.end(),{"--datetime",pendingClock_});
    optionsMenu_.openUtility(tr("DEVICE CLOCK"),{tr("Please wait...")},false);
    if(!serviceJob_.start(systemServiceExecutable_,std::move(arguments)))optionsMenu_.openUtility(tr("DEVICE CLOCK"),{tr(serviceJob_.error().c_str())},false);
}
void Application::openNetwork(){utility_=Utility::Network;startNetwork("wifi-status");}
void Application::startNetwork(const std::string& operation,const std::string& secret){
    serviceJob_.stop();serviceOperation_=operation;
    std::vector<std::string> args{"--operation",operation};
    if(operation=="wifi-power")args.insert(args.end(),{"--enabled",wifiPowered_?"false":"true"});
    if(operation=="wifi-connect" || operation=="wifi-disconnect"){
        if(selectedNetwork_>=networks_.size())return;
        args.insert(args.end(),{"--service",networks_[selectedNetwork_].id});
    }
    optionsMenu_.openUtility(tr(utility_==Utility::NetworkDiagnostics?"NETWORK / INTERNET":"INTERNET CONNECTION"),{tr(operation=="wifi-scan"?"Scanning networks...":operation=="wifi-connect"?"Connecting...":"Please wait...")},false);
    if(!serviceJob_.start(systemServiceExecutable_,std::move(args),secret,35)){
        if(textEntry_.isOpen() && utility_==Utility::NetworkDetail)showNetworkDetail();
        else optionsMenu_.openUtility(tr("INTERNET CONNECTION"),{tr(serviceJob_.error().c_str())},false);
    }
}
void Application::showNetwork(){
    utility_=Utility::Network;
    std::vector<std::string> rows{tr("Wi-Fi"),tr("Scan networks"),tr("Advanced network options")},values{tr(wifiPowered_?"ON":"OFF"),"",""};
    std::vector<bool> active{wifiPowered_,false,false};
    for(const auto& network:networks_){
        const bool connected=network.state=="ready" || network.state=="online";
        rows.push_back(network.name);values.push_back(connected?tr("Connected"):std::to_string(network.strength)+"%");active.push_back(connected);
    }
    optionsMenu_.openUtility(tr("INTERNET CONNECTION"),std::move(rows));optionsMenu_.setUtilityValues(std::move(values),std::move(active));
}
void Application::startNetworkAccess(const std::string& operation, const std::string& value, const std::string& secret){
    serviceJob_.stop();
    serviceOperation_="network-access-"+operation;
    utility_=Utility::NetworkAccess;
    const auto executable=companionExecutable(systemServiceExecutable_.parent_path(),"retrorun-network-access");
    optionsMenu_.openUtility(tr("ADVANCED NETWORK OPTIONS"),{tr("Please wait...")},false);
    if(!serviceJob_.start(executable,{operation,value},secret,25)){
        showNetworkAccess();
        if(!textEntry_.isOpen())notify(tr(serviceJob_.error().c_str()),true);
    }
}
void Application::showNetworkAccess(){
    utility_=Utility::NetworkAccess;
    const auto state=[](bool enabled, bool available=true){return tr(!available?"Unavailable":enabled?"ON":"OFF");};
    optionsMenu_.openUtility(tr("ADVANCED NETWORK OPTIONS"),{tr("Hostname"),tr("SSH / SFTP"),tr("Change SSH password"),
                        tr("Local discovery"),tr("Samba"),tr("Change Samba password"),tr("Local IP address")});
    optionsMenu_.setUtilityValues({hostname_,state(sshEnabled_),"",state(discoveryEnabled_,discoveryAvailable_),
                                   state(sambaEnabled_,sambaAvailable_),"",localAddress_.empty()?tr("Unavailable"):localAddress_},
                                  {false,sshEnabled_,false,discoveryEnabled_,sambaEnabled_,false,false});
    const auto address=hostname_.empty()?std::string{}:hostname_+".local";
    const auto username=std::string(tr("Username"))+": ";
    const auto ssh=localAddress_.empty()?std::string(tr("Local IP address unavailable")):"ssh root@"+localAddress_;
    const auto samba=address.empty()?std::string(tr("Hostname unavailable")):"smb://"+address+"/GAMES";
    optionsMenu_.setUtilityDescriptions({tr("Change this device's name on the local network."),
        ssh+"\n"+username+"root",
        tr("Change the root password used by SSH and SFTP."),
        address,
        samba+"\n"+username+"games",
        tr("Set the password for the Samba user games."),""},true);
    optionsMenu_.setUtilityFullScreen();
}
void Application::handleNetworkAccessReply(pugi::xml_node root){
    if(serviceJob_.succeeded() && root && !root.attribute("error")){
        hostname_=root.attribute("hostname").value();
        localAddress_=root.attribute("address").value();
        sshEnabled_=root.attribute("ssh").as_bool();
        discoveryEnabled_=root.attribute("discovery").as_bool();
        discoveryAvailable_=root.attribute("discoveryAvailable").as_bool();
        sambaEnabled_=root.attribute("samba").as_bool();
        sambaAvailable_=root.attribute("sambaAvailable").as_bool();
        if(serviceOperation_.find("-password")!=std::string::npos)notify(tr("Password changed"));
    }else{
        const auto error=root.attribute("error");
        notify(tr(error ? error.value() : "Network request failed"),true);
    }
    showNetworkAccess();
}
void Application::showNetworkDetail(){
    if(selectedNetwork_>=networks_.size()){showNetwork();return;}
    utility_=Utility::NetworkDetail;const auto& network=networks_[selectedNetwork_];
    const bool connected=network.state=="ready" || network.state=="online";
    optionsMenu_.openUtility(network.name,{tr(connected?"Disconnect":"Connect"),tr("Connect with password"),tr("Signal"),tr("Security"),tr("Status")});
    optionsMenu_.setUtilityValues({"","",std::to_string(network.strength)+"%",network.security,tr(connected?"Connected":"Not connected")},{false,false,false,false,connected});
}
void Application::handleSystemServiceReply(pugi::xml_node root){
    if(serviceOperation_.rfind("cores-",0)==0){handleCoreUpdateReply(root);return;}
    if(serviceOperation_.rfind("controls-",0)==0){
        controlKeys_.clear();controlLabels_.clear();controlValues_.clear();controlChoices_.clear();
        std::vector<std::string> rows,values;std::vector<bool> active;
        for(auto item:root.children("mapping")){
            controlKeys_.push_back(item.attribute("key").value());controlLabels_.push_back(item.attribute("label").value());controlValues_.push_back(item.attribute("value").value());
            rows.push_back(tr(controlLabels_.back().c_str()));values.push_back(controlValues_.back().empty()?tr("Auto"):controlValues_.back());active.push_back(!controlValues_.back().empty());
        }
        for(auto item:root.children("choice"))controlChoices_.push_back(item.attribute("value").value());
        rows.push_back(tr("Restore default mappings"));values.push_back("");active.push_back(false);
        utility_=Utility::Controls;optionsMenu_.openUtility(tr("GAME CONTROLS"),std::move(rows));optionsMenu_.setUtilityValues(std::move(values),std::move(active));optionsMenu_.setUtilitySelection(controlSelected_);return;
    }

    if(serviceOperation_.rfind("clock-",0)==0){
        utility_=Utility::ClockSettings;
        if(!root.attribute("supported").as_bool()){optionsMenu_.openUtility(tr("DEVICE CLOCK"),{tr("Clock controls require RetroRun OS")},false);return;}
        clockAutomatic_=root.attribute("automatic").as_bool();clockLocal_=root.attribute("local").value();
        optionsMenu_.openUtility(tr("DEVICE CLOCK"),{tr("Automatic network time"),tr("Set date and time"),tr("Current local time")});
        optionsMenu_.setUtilityValues({tr(clockAutomatic_?"ON":"OFF"),"",clockLocal_},{clockAutomatic_,false,false});return;
    }

    if(serviceOperation_=="achievements-games" || serviceOperation_=="achievements-trophies" || serviceOperation_=="achievements-badge"){handleAchievementActivity(root);return;}
    if(serviceOperation_.rfind("achievements-",0)==0){
        achievementEncore_=root.attribute("encore").as_bool();achievementEnabled_=root.attribute("enabled").as_bool();achievementConfigured_=root.attribute("configured").as_bool();achievementUsername_=root.attribute("username").value();
        if(serviceOperation_=="achievements-login"){
            notify("Signed in");if(achievementReturnToActivity_ && achievementConfigured_){returnToAchievementActivity(true);return;}
        }
        if(achievementActivityPending_){achievementActivityPending_=false;loadAchievementGames();return;}
        showAchievementAccount();return;
    }
    if(serviceOperation_.rfind("volume-",0)==0){
        audioVolume_=root.attribute("volume")?std::clamp(root.attribute("volume").as_int(),0,100):-1;
        audioEnabled_=root.attribute("enabled").as_bool(audioVolume_>0);
        if(audioVolume_<0)notify(*root.attribute("error").value()?root.attribute("error").value():"Audio volume control unavailable",true);
        else if(serviceOperation_!="volume-status")volumeOverlay_.show(audioVolume_,SDL_GetTicks());
        showAudio();return;
    }
    networks_.clear();wifiPowered_=root.attribute("powered").as_bool();
    for(auto item:root.children("network")){
        if(networks_.size()>=256)break;
        networks_.push_back({item.attribute("id").value(),item.attribute("name").value(),item.attribute("state").value(),
            item.attribute("security").value(),std::min(100u,item.attribute("strength").as_uint()),item.attribute("remembered").as_bool()});
    }
    if(utility_==Utility::NetworkDiagnostics){
        const auto connected=std::find_if(networks_.begin(),networks_.end(),[](const WifiNetwork& network){return network.state=="online" || network.state=="ready";});
        const bool found=connected!=networks_.end();
        const auto local=std::string(root.attribute("localIp").value()),publicIp=std::string(root.attribute("publicIp").value());
        optionsMenu_.openUtility(tr("NETWORK / INTERNET"),{tr("Wi-Fi status"),tr("Network"),tr("Signal"),tr("Local IP address"),tr("Public IP address"),tr("Internet")},false);
        const bool verified=!publicIp.empty() || (found && connected->state=="online");
        optionsMenu_.setUtilityValues({tr(root.attribute("wifiUnavailable").as_bool()?"Unavailable":wifiPowered_?"Enabled":"Disabled"),found?connected->name:tr("Not connected"),found?std::to_string(connected->strength)+"%":tr("Unavailable"),local.empty()?tr("Unavailable"):local,publicIp.empty()?tr("Unavailable"):publicIp,tr(verified?"Verified":"Not verified")},{false,false,false,false,false,false});
        return;
    }
    showNetwork();
}
void Application::openDiagnostics(int selected){
    diagnosticTone_.fadeOutAndStop();if(!diagnosticTone_.active())uiSounds_.resume();utility_=Utility::Diagnostics;
    optionsMenu_.openUtility(tr("DIAGNOSTICS"),{tr("Controller test"),tr("Audio test"),tr("Rumble test"),tr("Network / Internet"),tr("Battery / Power")});optionsMenu_.setUtilitySelection(selected);redraw_=true;
}
void Application::showPowerDiagnostics(){
    auto rows=powerDiagnosticRows(batteryMonitor_.information(),batteryMonitor_.statistics());
    optionsMenu_.setUtilityRows(std::move(rows.labels));
    optionsMenu_.setUtilityValues(std::move(rows.values),{});
    optionsMenu_.setUtilityDecorations(std::move(rows.decorations));
    powerRevision_=batteryMonitor_.revision();redraw_=true;
}
void Application::openControllerTest(){
    utility_=Utility::ControllerTest;diagnosticExit_.reset();diagnosticPolled_=0;
    optionsMenu_.openUtility(tr("CONTROLLER TEST"),{tr("D-pad"),tr("Buttons"),tr("Shoulders"),tr("Triggers"),tr("Left stick"),tr("Right stick")},false);
    optionsMenu_.setUtilityFullScreen();
    updateDiagnostics(SDL_GetTicks());
}
void Application::openAudio(bool fromSettings){
    audioFromSettings_=fromSettings;audioSelection_=0;
    if(fromSettings){requestAudio("volume-status");return;}
    utility_=Utility::SoundTest;showAudio();
}
void Application::requestAudio(const std::string& operation,int percent){
    serviceJob_.stop();serviceOperation_=operation;utility_=Utility::AudioSettings;
    optionsMenu_.openUtility(tr("AUDIO"),{tr("Please wait...")},false);
    std::vector<std::string> args{"--operation",operation,"--config",(configDirectory_/"audio-volume.state").string()};
    if(operation=="volume-set")args.insert(args.end(),{"--percent",std::to_string(std::clamp(percent,0,100))});
    if(operation=="volume-enable")args.insert(args.end(),{"--enabled",audioEnabled_?"false":"true"});
    if(!serviceJob_.start(systemServiceExecutable_,std::move(args))){notify(serviceJob_.error(),true);showAudio();}
}
void Application::showAudio(){
    if(audioFromSettings_){
        utility_=Utility::None;optionsMenu_.setDeviceAudio(audioVolume_,audioEnabled_);
        optionsMenu_.openSettings(settings_.language,audioSelection_==1?15:7);return;
    }
    utility_=Utility::SoundTest;
    optionsMenu_.openUtility(tr("AUDIO TEST"),{tr("Test left speaker"),tr("Test right speaker"),tr("Test stereo sound")});
}
void Application::openDeviceVolume(){
    utility_=Utility::AudioVolume;std::vector<std::string> rows;int active=0;
    for(int value=0;value<=100;++value)if(value%5==0 || value==audioVolume_){if(value==audioVolume_)active=static_cast<int>(rows.size());rows.push_back(std::to_string(value)+"%");}
    optionsMenu_.openUtility(tr("Master volume"),std::move(rows));optionsMenu_.setUtilityActive(active);optionsMenu_.setUtilitySelection(active);
}
void Application::updateDiagnostics(Uint32 now){
    if(diagnosticTone_.update()){if(!diagnosticTone_.active())uiSounds_.resume();redraw_=true;}
    if(utility_!=Utility::ControllerTest || !optionsMenu_.isOpen())return;
    idle_.reset(now);
    const bool back=controller_ && SDL_GameControllerGetButton(controller_,SDL_CONTROLLER_BUTTON_B);
    if(diagnosticExit_.update(back,now)){
        openDiagnostics(0);navigationRepeat_.reset();wakeGuard_=true;woke_=now;return;
    }
    if(diagnosticPolled_ && now-diagnosticPolled_<100)return;
    diagnosticPolled_=now;
    if(!controller_){optionsMenu_.setUtilityValues({tr("Controller unavailable")},{false});redraw_=true;return;}
    const auto pressed=[&](SDL_GameControllerButton button){return SDL_GameControllerGetButton(controller_,button)!=0;};
    auto buttons=[&](std::initializer_list<std::pair<SDL_GameControllerButton,const char*>> list){std::string value;for(const auto& pair:list)if(pressed(pair.first)){if(!value.empty())value+=' ';value+=pair.second;}return value.empty()?std::string("—"):value;};
    const auto hasAxis=[&](SDL_GameControllerAxis axis){return SDL_GameControllerGetBindForAxis(controller_,axis).bindType!=SDL_CONTROLLER_BINDTYPE_NONE;};
    auto axis=[&](SDL_GameControllerAxis axis){return hasAxis(axis)?std::to_string(SDL_GameControllerGetAxis(controller_,axis)*100/32767)+"%":std::string(tr("Unavailable"));};
    std::vector<std::string> rows{tr("D-pad"),tr("Buttons"),tr("Shoulders")};
    std::vector<std::string> values{
        buttons({{SDL_CONTROLLER_BUTTON_DPAD_UP,"U"},{SDL_CONTROLLER_BUTTON_DPAD_DOWN,"D"},{SDL_CONTROLLER_BUTTON_DPAD_LEFT,"L"},{SDL_CONTROLLER_BUTTON_DPAD_RIGHT,"R"}}),
        buttons({{SDL_CONTROLLER_BUTTON_A,"A"},{SDL_CONTROLLER_BUTTON_B,"B"},{SDL_CONTROLLER_BUTTON_X,"X"},{SDL_CONTROLLER_BUTTON_Y,"Y"},{SDL_CONTROLLER_BUTTON_START,"START"},{SDL_CONTROLLER_BUTTON_BACK,"SELECT"}})+(back?"  "+std::to_string(diagnosticExit_.progress(now))+"%":""),
        buttons({{SDL_CONTROLLER_BUTTON_LEFTSHOULDER,"L1"},{SDL_CONTROLLER_BUTTON_RIGHTSHOULDER,"R1"},{SDL_CONTROLLER_BUTTON_LEFTSTICK,"L3"},{SDL_CONTROLLER_BUTTON_RIGHTSTICK,"R3"}})};
    if(hasAxis(SDL_CONTROLLER_AXIS_TRIGGERLEFT) || hasAxis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT)){rows.push_back(tr("Triggers"));values.push_back("L2 "+axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT)+"  R2 "+axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT));}
    if(hasAxis(SDL_CONTROLLER_AXIS_LEFTX) || hasAxis(SDL_CONTROLLER_AXIS_LEFTY)){rows.push_back(tr("Left stick"));values.push_back("X "+axis(SDL_CONTROLLER_AXIS_LEFTX)+"  Y "+axis(SDL_CONTROLLER_AXIS_LEFTY));}
    if(hasAxis(SDL_CONTROLLER_AXIS_RIGHTX) || hasAxis(SDL_CONTROLLER_AXIS_RIGHTY)){rows.push_back(tr("Right stick"));values.push_back("X "+axis(SDL_CONTROLLER_AXIS_RIGHTX)+"  Y "+axis(SDL_CONTROLLER_AXIS_RIGHTY));}
    optionsMenu_.setUtilityRows(std::move(rows));
    optionsMenu_.setUtilityValues(std::move(values),{});redraw_=true;
}
bool Application::handlePlatformUtility(OptionsMenu::Request request){
    if(handleCoreUpdateUtility(request))return true;
    if(utility_==Utility::Controls || utility_==Utility::ControlChoice || utility_==Utility::ControlReset){
        if(request==OptionsMenu::Request::UtilityBack){
            if(utility_==Utility::Controls){serviceJob_.stop();utility_=Utility::None;optionsMenu_.openSettings(settings_.language,9);}else openControls();return true;
        }
        if(request==OptionsMenu::Request::ConfirmUtility && utility_==Utility::ControlReset){openControls("controls-reset");return true;}
        if(request!=OptionsMenu::Request::UtilitySelect)return true;
        const auto selected=static_cast<std::size_t>(optionsMenu_.utilitySelection());
        if(utility_==Utility::ControlChoice){if(selected<=controlChoices_.size())openControls("controls-set",selected?controlChoices_[selected-1]:"");return true;}
        if(selected<controlKeys_.size()){
            controlSelected_=static_cast<int>(selected);std::vector<std::string> rows{tr("Auto")};rows.insert(rows.end(),controlChoices_.begin(),controlChoices_.end());int applied=0;
            const auto found=std::find(controlChoices_.begin(),controlChoices_.end(),controlValues_[selected]);if(found!=controlChoices_.end())applied=static_cast<int>(found-controlChoices_.begin())+1;
            utility_=Utility::ControlChoice;optionsMenu_.openUtility(tr(controlLabels_[selected].c_str()),std::move(rows));optionsMenu_.setUtilityActive(applied);optionsMenu_.setUtilitySelection(applied);
        }else if(selected==controlKeys_.size()){controlSelected_=static_cast<int>(selected);utility_=Utility::ControlReset;optionsMenu_.openUtilityQuestion(tr("GAME CONTROLS"),tr("Restore all global button mappings? System and game overrides are kept."),tr("Restore"));}
        return true;
    }

    if(utility_==Utility::ClockSettings || utility_==Utility::ClockConfirm){
        if(request==OptionsMenu::Request::ApplyClock){
            pendingClock_=optionsMenu_.manualClockValue();utility_=Utility::ClockConfirm;
            optionsMenu_.openUtilityQuestion(tr("DEVICE CLOCK"),tr("Apply this local date and time?")+std::string(" ")+pendingClock_,tr("Apply"));return true;
        }
        if(request==OptionsMenu::Request::UtilityBack){
            if(optionsMenu_.page()==OptionsMenu::Page::ManualClock || utility_==Utility::ClockConfirm){openClock();return true;}
            serviceJob_.stop();utility_=Utility::None;
            try{optionsMenu_.openDateTime(settings_.clock24Hour,settings_.dateFormat,timeService_.zones(),timeService_.timezone());}catch(...){optionsMenu_.openSettings(settings_.language,5);}return true;
        }
        if(request==OptionsMenu::Request::ConfirmUtility && utility_==Utility::ClockConfirm){openClock("clock-set");return true;}
        if(request==OptionsMenu::Request::UtilitySelect){
            if(optionsMenu_.utilitySelection()==0)openClock("clock-auto");
            else if(optionsMenu_.utilitySelection()==1){
                if(clockAutomatic_)notify("Disable automatic network time before setting the clock",true);
                else optionsMenu_.openManualClock(clockLocal_);
            }
        }
        return true;
    }
    if(utility_==Utility::AchievementsSettings){
        if(request==OptionsMenu::Request::UtilityBack){serviceJob_.stop();if(achievementReturnToActivity_){returnToAchievementActivity(false);return true;}utility_=Utility::None;optionsMenu_.openSettings(settings_.language,6);return true;}
        if(request==OptionsMenu::Request::ConfirmUtility){startAchievementAccount("achievements-logout");return true;}
        if(request==OptionsMenu::Request::UtilitySelect){
            const auto index=optionsMenu_.utilitySelection();
            if(index==0 && (achievementConfigured_ || achievementEnabled_))startAchievementAccount("achievements-enable");
            else if(index==2)startAchievementAccount("achievements-encore");
            else if(index==3)optionsMenu_.confirmUtility(tr("SIGN OUT OF RETROACHIEVEMENTS?"));
            else {textPurpose_=TextPurpose::AchievementUsername;textEntry_.open(tr("RETROACHIEVEMENTS USERNAME"),achievementUsername_);}
            return true;
        }
    }
    if(utility_==Utility::ControllerPrompt){
        if(request==OptionsMenu::Request::UtilityBack){openDiagnostics(0);return true;}
        if(request==OptionsMenu::Request::ConfirmUtility){openControllerTest();return true;}
        return true;
    }
    using Request=OptionsMenu::Request;
    const auto selected=static_cast<std::size_t>(optionsMenu_.utilitySelection());
    if(request==Request::UtilityBack){
        if(utility_==Utility::MusicVolume || utility_==Utility::EffectsVolume){const bool effects=utility_==Utility::EffectsVolume;utility_=Utility::None;optionsMenu_.openSettings(settings_.language,effects?23:18);return true;}
        if(utility_==Utility::AudioVolume){showAudio();return true;}
        if(utility_==Utility::AudioSettings){serviceJob_.stop();showAudio();return true;}
        if(utility_==Utility::NetworkDiagnostics){serviceJob_.stop();openDiagnostics(3);return true;}
        if(utility_==Utility::NetworkDetail || utility_==Utility::NetworkAccess){serviceJob_.stop();showNetwork();return true;}
        if(utility_==Utility::Network){serviceJob_.stop();utility_=Utility::None;optionsMenu_.openSettings(settings_.language,8);return true;}
        if(utility_==Utility::ControllerTest){openDiagnostics();return true;}
        if(utility_==Utility::PowerDiagnostics){openDiagnostics(4);return true;}
        if(utility_==Utility::SoundTest){serviceJob_.stop();diagnosticTone_.fadeOutAndStop();if(!diagnosticTone_.active())uiSounds_.resume();if(audioFromSettings_){utility_=Utility::None;optionsMenu_.openSettings(settings_.language,7);}else openDiagnostics(1);return true;}
    }
    if(request!=Request::UtilitySelect)return false;
    if(utility_==Utility::NetworkDiagnostics || utility_==Utility::PowerDiagnostics)return true;
    if(utility_==Utility::Network){
        if(selected==0)startNetwork("wifi-power");else if(selected==1)startNetwork("wifi-scan");
        else if(selected==2)startNetworkAccess("status");
        else if(selected-3<networks_.size()){selectedNetwork_=selected-3;showNetworkDetail();}return true;
    }
    if(utility_==Utility::NetworkAccess){
        if(selected==0){
            textPurpose_=TextPurpose::NetworkHostname;
            textEntry_.open(tr("HOSTNAME"),hostname_,false,63);
        }else if(selected==1)startNetworkAccess("ssh",sshEnabled_?"false":"true");
        else if(selected==2){
            textPurpose_=TextPurpose::SshPassword;
            textEntry_.open(tr("NEW SSH PASSWORD"),{},true,64);
        }else if(selected==3 && discoveryAvailable_)startNetworkAccess("discovery",discoveryEnabled_?"false":"true");
        else if(selected==4 && sambaAvailable_)startNetworkAccess("samba",sambaEnabled_?"false":"true");
        else if(selected==5 && sambaAvailable_){
            textPurpose_=TextPurpose::SambaPassword;
            textEntry_.open(tr("NEW SAMBA PASSWORD"),{},true,64);
        }else if(selected!=6)notify(tr("Service unavailable"),true);
        redraw_=true;return true;
    }
    if(utility_==Utility::NetworkDetail){
        if(selectedNetwork_>=networks_.size())return true;
        const auto& network=networks_[selectedNetwork_];const bool connected=network.state=="ready" || network.state=="online";
        if(selected==0 && connected){startNetwork("wifi-disconnect");return true;}
        if(selected>1)return true;
        if(network.security.find("ieee8021x")!=std::string::npos){notify("Enterprise Wi-Fi authentication is not supported yet",true);return true;}
        if(selected==1 || (!network.remembered && network.security!="none" && !network.security.empty())){
            textPurpose_=TextPurpose::WifiPassword;textEntry_.open(tr("WI-FI PASSWORD"),{},true);redraw_=true;
        }else startNetwork("wifi-connect");return true;
    }
    if(utility_==Utility::Diagnostics){
        if(selected==0){
            utility_=Utility::ControllerPrompt;
            optionsMenu_.openUtilityQuestion(tr("CONTROLLER TEST"),tr("Test the buttons and sticks. Hold B for one second to exit. Start the test?"),tr("Start test"));
        }else if(selected==1)openAudio();
        else if(selected==3){utility_=Utility::NetworkDiagnostics;startNetwork("network-diagnostics");}
        else if(selected==4){
            utility_=Utility::PowerDiagnostics;
            optionsMenu_.openUtility(tr("DIAGNOSTICS"),{tr("Reading power supplies...")},false);
            optionsMenu_.setUtilityFullScreen();powerRevision_=~batteryMonitor_.revision();
        }
        else if(!hapticFeedback_.pulse(SDL_GetTicks(),true))notify("Rumble unavailable",true);
        else notify("Rumble test sent");return true;
    }
    if(utility_==Utility::MusicVolume || utility_==Utility::EffectsVolume){
        const bool effects=utility_==Utility::EffectsVolume;
        auto candidate=settings_;
        (effects?candidate.effectsVolume:candidate.musicVolume)=std::min(100,static_cast<int>(selected)*5);
        applyMusicSettings(candidate);utility_=Utility::None;optionsMenu_.openSettings(settings_.language,effects?23:18);return true;
    }
    if(utility_==Utility::AudioVolume){
        int index=0;
        for(int value=0;value<=100;++value)if(value%5==0 || value==audioVolume_){if(index++==static_cast<int>(selected)){requestAudio("volume-set",value);break;}}
        return true;
    }
    if(utility_==Utility::SoundTest){
        const auto channel=selected;if(channel>2)return true;
        backgroundMusic_.stop();musicRequested_=MusicMode::Off;uiSounds_.suspend();if(!diagnosticTone_.start(static_cast<int>(channel))){uiSounds_.resume();notify("Audio test unavailable",true);}return true;
    }
    return false;
}
