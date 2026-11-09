#include "Application.h"
#include "i18n/Messages.h"
#include "artwork/VintageCover.h"
#include <pugixml.hpp>
#include <iostream>

bool Application::startArcadeCheck(const System& system,const Game& game,const LaunchRequest& request,int resumeSlot,const std::string& resumeState){
    const auto core=request.corePath.filename().string();
    if(core!="fbneo_libretro.so" && core!="mame2003_plus_libretro.so")return false;
    const auto worker=coreServiceExecutable_.parent_path()/"retrorun-arcade-check";
    if(!std::filesystem::is_regular_file(worker)){
        std::cerr<<"Arcade validation unavailable: worker not installed\n";notify("Arcade validation unavailable",true);return false;
    }
    // The request is already resolved, including per-game core and BIOS source.
    // Hold that exact request across the worker/dialog instead of resolving twice.
    if(arcadeCheckJob_.running())arcadeCheckJob_.stop();
    auto catalog=coreServiceExecutable_.parent_path()/"../share/retrorun-arcade-check";
    if(!std::filesystem::is_directory(catalog))catalog="/usr/share/retrorun-arcade-check";
    const auto cache=vintage::cacheDirectory().parent_path()/"arcade-check";
    std::cerr<<"Arcade check request: core="<<request.corePath<<" rom="<<request.arguments.back()<<" bios="<<request.systemDirectory<<'\n';
    pendingArcadeLaunch_=PendingArcadeLaunch{system,game,request,resumeSlot,resumeState};
    std::vector<std::string> arguments{"--core",request.corePath.string(),"--rom",request.arguments.back(),"--bios",request.systemDirectory.string(),"--cache",cache.string(),"--catalog",catalog.string()};
    for(std::size_t i=0;i+1<request.arguments.size();++i)if(request.arguments[i]=="-c"){arguments.push_back("--config");arguments.push_back(request.arguments[i+1]);break;}
    if(!arcadeCheckJob_.start(worker,std::move(arguments), {},30)){
        pendingArcadeLaunch_.reset();notify("Arcade validation unavailable",true);return false;
    }
    optionsMenu_.openUtilityText(tr("CHECKING ARCADE ROM"),tr("Checking ROM and BIOS dependencies...\nB: Cancel"));redraw_=true;return true;
}
void Application::updateArcadeCheck(){
    if(!pendingArcadeLaunch_)return;
    if(arcadeCheckJob_.running()){
        if(!windowFocused_ || displaySleeping_ || !arcadeCheckJob_.poll())return;
        pugi::xml_document document;const bool parsed=arcadeCheckJob_.succeeded() && document.load_string(arcadeCheckJob_.response().c_str());
        const auto root=document.child("arcadeCheck");const std::string status=parsed?root.attribute("status").value():"unavailable";
        const std::string details=parsed?root.child_value("message"):arcadeCheckJob_.error();
        std::cerr<<"Arcade pre-launch ["<<pendingArcadeLaunch_->game.name<<"] "<<status<<" core="<<root.attribute("core").value()<<" revision="<<root.attribute("revision").value()<<" cached="<<root.attribute("cached").as_bool()<<" decodedBytes="<<root.attribute("decodedBytes").value()<<" elapsedMs="<<root.attribute("elapsedMs").value()<<": "<<details<<'\n';
        if(status=="issue"){
            std::string heading;const std::string kind=root.attribute("kind").value();
            heading=tr(kind=="bios"?"Missing BIOS":kind=="parent"?"Missing parent ROM":kind=="data"?"Missing game data":"Invalid ROM contents");
            optionsMenu_.openFirmware(heading+" — "+pendingArcadeLaunch_->game.name+"\n\n"+details+"\n"+tr("Launch anyway?"),tr("Launch Anyway"),tr("ARCADE VALIDATION"));redraw_=true;return;
        }
        if(status!="ok")notify("Arcade validation unavailable",true);
        auto pending=std::move(*pendingArcadeLaunch_);pendingArcadeLaunch_.reset();optionsMenu_.close();
        launchGame(pending.system,pending.game,true,pending.resumeSlot,pending.resumeState,&pending.request);return;
    }
    if(optionsMenu_.page()!=OptionsMenu::Page::Firmware)pendingArcadeLaunch_.reset();
}
