#include "Application.h"
#include "ui/UiViewport.h"
#include "library/PortsLibrary.h"
#include "platform/CompanionExecutable.h"
#include "i18n/Messages.h"
#include <cstdlib>

void Application::enterPorts(){
    if(!portsInitialized_){
        portsInitialized_=portsList_.initialize();portsSystem_.name="ports";portsSystem_.fullName="Ports";
        portsList_.setThemeColors(nativeTheme_.colors);portsList_.setCoverStyle(settings_.coverStyle);
        portsList_.setMetadataVisible(settings_.showMetadata);portsList_.setSectionHeadingVisible(false);
        portsList_.setAnimationLevel(settings_.animationLevel);portsList_.setAnimationsEnabled(settings_.uiAnimations);
    }
    const auto previous=portsList_.selectedGame()?portsList_.selectedGame()->path:portsResume_;
    portsRoot_="/storage/roms/ports";
    pugi::xml_document config;if(config.load_file((configDirectory_/"ports.xml").c_str())){
        const std::filesystem::path configured=config.child("ports").attribute("path").as_string();
        if(configured.is_absolute())portsRoot_=configured.string();
    }
    portsSystem_.path=portsRoot_;
    try{portsList_.setContent(&portsSystem_,ports::scan(portsRoot_));}
    catch(const std::exception& error){portsList_.setContent(&portsSystem_,{});notify(error.what(),true);}
    portsList_.setEmptyMessage(tr("No ports found."),tr("Press X, then A to open PortMaster."));
    if(!portsResume_.empty()){portsList_.selectGame(portsResume_);portsResume_.clear();}else if(!previous.empty())portsList_.selectGame(previous);
    redraw_=true;
}
void Application::openPortsOptions(){
    utility_=Utility::Ports;optionsMenu_.openUtility(tr("Ports"),{tr("PortMaster"),tr("Refresh library"),tr("Ports folder"),tr("Help")});
    optionsMenu_.setUtilityDescriptions({tr("Install and manage native ports with PortMaster."),tr("Reload installed ports and artwork."),portsRoot_,tr("Ports may require additional game data. Read each port's instructions.")});
}
void Application::launchPort(bool manager){
    try{
        LaunchRequest request;std::string selected;
        if(manager){
            const auto wrapper=companionExecutable(systemServiceExecutable_.parent_path(),"retrorun-portmaster");
            if(!std::filesystem::is_regular_file(wrapper))throw std::runtime_error("PortMaster is not installed in this build.");
            request.arguments={wrapper.string(),portsRoot_};request.workingDirectory=configDirectory_;
            if(const auto* game=portsList_.selectedGame())selected=game->path;
        }else{
            const auto* game=portsList_.selectedGame();if(!game){openPortsOptions();return;}
            request=ports::prepare(portsRoot_,game->path);selected=game->path;
            const auto wrapper=companionExecutable(systemServiceExecutable_.parent_path(),"retrorun-port");
            if(std::filesystem::is_regular_file(wrapper))request.arguments={wrapper.string(),portsRoot_,game->path};
        }
        if(!session_)throw std::runtime_error("Session supervisor unavailable");
        cancelUiMotion();backgroundMusic_.stop();musicRequested_=MusicMode::Off;if(scrapeJob_.running())scrapeJob_.stop();
        // Native scripts own their controls/runtime; never use libretro preparation.
        pendingSession_=session_->prepare(request,"ports",selected,"ports");
        utility_=Utility::None;optionsMenu_.close();running_=false;
    }catch(const std::exception& error){utility_=Utility::PortsInfo;optionsMenu_.openUtilityText(tr("Ports"),tr(error.what()));redraw_=true;}
}
bool Application::handlePortsKey(SDL_Keycode key){
    if(navigation_.section()!=Navigation::Section::Ports)return false;
    if(key==SDLK_UP)portsList_.previous();else if(key==SDLK_DOWN)portsList_.next();
    else if(key==SDLK_RETURN || key==SDLK_SPACE)launchPort();
    else if(key==SDLK_PAGEUP || key==SDLK_PAGEDOWN){int w,h;getUiViewportSize(renderer_,&w,&h);portsList_.page(key==SDLK_PAGEUP?-1:1,h);}
    else if(key==SDLK_f || key==SDLK_y)openPortsOptions();
    else if(key==SDLK_ESCAPE || key==SDLK_BACKSPACE){portsList_.cancelAnimations();navigation_.select(Navigation::Section::Extra);shellView_.setExtraMode(true);shellView_.selectTool(12);}
    else return false;redraw_=true;return true;
}
bool Application::handlePortsUtility(OptionsMenu::Request request){
    if(utility_!=Utility::Ports && utility_!=Utility::PortsInfo && utility_!=Utility::PortsFolders)return false;
    if(request==OptionsMenu::Request::UtilityBack){utility_=Utility::None;optionsMenu_.close();return true;}
    if(request!=OptionsMenu::Request::UtilitySelect || utility_==Utility::PortsInfo)return true;
    const auto index=optionsMenu_.utilitySelection();
    if(utility_==Utility::PortsFolders){
        if(index<0 || std::size_t(index)>=portsFolders_.size())return true;
        pugi::xml_document config;config.append_child("ports").append_attribute("path")=portsFolders_[index].second.c_str();
        const auto file=configDirectory_/"ports.xml",temporary=configDirectory_/"ports.xml.tmp";
        if(!config.save_file(temporary.c_str())){notify("Cannot save settings",true);return true;}
        std::error_code error;std::filesystem::rename(temporary,file,error);
        if(error){notify(error.message(),true);return true;}enterPorts();openPortsOptions();return true;
    }
    if(index==0)launchPort(true);
    else if(index==1){enterPorts();utility_=Utility::None;optionsMenu_.close();}
    else if(index==2){
        portsFolders_={{tr("Internal storage"),"/storage/roms/ports"}};
        for(const auto& card:GameStorages::discover())if(card.root!="/storage/roms")portsFolders_.push_back({tr(card.label.c_str()),card.root/"ports"});
        utility_=Utility::PortsFolders;std::vector<std::string> rows,descriptions;
        for(const auto& item:portsFolders_){rows.push_back(item.first);descriptions.push_back(item.second.string());}
        optionsMenu_.openUtility(tr("Ports folder"),std::move(rows));optionsMenu_.setUtilityDescriptions(std::move(descriptions));
    }
    else{utility_=Utility::PortsInfo;optionsMenu_.openUtilityText(tr("Help"),tr("Copy each port's .sh launcher and its data folder into the ports folder. PortMaster installs supported ports here. Some games require your own data files. Use the port's exit hotkey to return to the launcher."));}
    return true;
}
