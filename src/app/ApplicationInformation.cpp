#include "Application.h"

void Application::updateInformation(Uint32 now)
{
    const auto page=infoMenu_.page();
    const bool opened=page!=informationPage_ || infoMenu_.revision()!=informationRevision_;
    informationRevision_=infoMenu_.revision();
    informationPage_=page;
    if(page!=InfoMenu::Page::Info && page!=InfoMenu::Page::QuickInfo)return;
    if(!opened && now-informationSampled_<5000)return;
    informationSampled_=now;
    // Called only for visible information pages. Rendering receives snapshots;
    // no view invokes /proc, /sys, mount or file-size providers.
    if(page==InfoMenu::Page::QuickInfo){
        if(infoMenu_.setQuickStatus(systemInfo_.quickStatus(settings_.clock24Hour,settings_.dateFormat)))redraw_=true;
    }else{
        char* base=SDL_GetBasePath();const std::filesystem::path directory=base?base:".";SDL_free(base);
        prepareStorageRoots();
        const auto games=storageRoots_.empty()?std::filesystem::path{}:storageRoots_.front().path;
        if(infoMenu_.setInformation(systemInfo_.information(directory,games,RETRORUN_LAUNCHER_VERSION)))redraw_=true;
    }
}
