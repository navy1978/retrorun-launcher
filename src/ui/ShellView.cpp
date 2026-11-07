#include "ThemeFont.h"
#include "UiStyle.h"
#include "ShellView.h"
#include "i18n/Messages.h"
#include "ThemeAssets.h"
#include <algorithm>
#include <filesystem>

namespace {
const char* sections[] = {"SYSTEMS", "FAVORITES", "ACTIVITY", "TOOLS"};
}

bool ShellView::initialize() {
    if (font_ && notificationFont_ && activeTabFont_) return true;
    for(const char* path:themeFontCandidates({"/System/Library/Fonts/Supplemental/Arial.ttf",
            "/System/Library/Fonts/Supplemental/Arial Unicode.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/TTF/DejaVuSans.ttf",
            "/usr/share/fonts/liberation/LiberationSans-Regular.ttf"})) {
        if (std::filesystem::exists(path)) font_ = TTF_OpenFont(path,UiStyle::footer);
        if (font_) { notificationFont_=TTF_OpenFont(path,UiStyle::secondary);activeTabFont_=TTF_OpenFont(path,UiStyle::footer+2);return notificationFont_ && activeTabFont_; }
    }
    return false;
}

void ShellView::renderNavigation(SDL_Renderer* renderer,int width,int height,Navigation::Section section) {
    (void)height;
    const int margin=std::max(12,width/32), cell=(width-2*margin)/4;
    for (int i=0;i<4;++i) {
        const int active=section==Navigation::Section::Tools || section==Navigation::Section::FreeGames?3:static_cast<int>(section);
        const bool selected=i==active;
        const int center=margin+cell*i+cell/2;
        text_[i].draw(renderer,selected?activeTabFont_:font_,tr(sections[i]),center,18,selected?255:175,cell-12,0,TextAlign::Center,colors_.text);
        if(selected) {
            // Same tab cells and hit/navigation model; only the active page has
            // an accent. No border closes it off from the content below.
            UiStyle::color(renderer,colors_.focus);
            SDL_Rect underline{margin+cell*i+cell/8,30,cell*3/4,2};
            SDL_RenderFillRect(renderer,&underline);
        }
    }
}

void ShellView::renderSection(SDL_Renderer* renderer,int width,int height,Navigation::Section section) {
    if (section!=Navigation::Section::Tools) {
        if (section==Navigation::Section::Activity)
            text_[5].draw(renderer,font_,tr("Play a game to start your activity."),width/2,height/2,160,width-32);
        return;
    }
    if (!toolsInitialized_) {
        toolsList_.initialize();
        toolsList_.configureConsoleArtwork(defaultThemeDirectory(),"tools");
        toolsList_.useMenuLabels(defaultThemeDirectory());
        toolsInitialized_=true; // Attempt font/theme discovery only once, even if unavailable.
        tools_.resize(toolCount);
        tools_[0].name="settings";
        tools_[1].name="file-manager";
        tools_[2].name="internet-archive";
        tools_[3].name="media";
        tools_[4].name="scripts";
        tools_[5].name="backup";
        tools_[6].name="diagnostics";
        tools_[8].name="logs";
        tools_[9].name="about";
        tools_[7].name="emulator-tests";
        tools_[10].name="free-games";
        toolsList_.setSystems(&tools_);
    }
    // Keep translated text fallbacks for missing theme assets.
    tools_[0].fullName=tr("Settings");
    tools_[1].fullName=tr("File Manager");
    tools_[2].fullName=tr("Internet Archive");
    tools_[3].fullName=tr("Media");
    tools_[4].fullName=tr("Scripts");
    tools_[5].fullName=tr("Backup & Restore");
    tools_[6].fullName=tr("Diagnostics");
    tools_[8].fullName=tr("Logs");
    tools_[9].fullName=tr("About");
    tools_[7].fullName=tr("Emulator Test Suite");
    tools_[10].fullName=tr("FREE GAMES");
    if (toolsList_.selectedSystem()!=&tools_[selectedTool_])
        toolsList_.selectSystem(tools_[selectedTool_].name);
    toolsList_.render(renderer,width,height);
}
void ShellView::clearTextures() { toolsList_.clearTextures(); toast_.clearTextures(); footer_.clear(); for (auto& text:text_) text.clear(); }
void ShellView::shutdown() {
    clearTextures();
    toolsList_.shutdown();
    toolsInitialized_=false;
    if (font_) { TTF_CloseFont(font_); font_=nullptr; }
    if(notificationFont_){TTF_CloseFont(notificationFont_);notificationFont_=nullptr;}
    if(activeTabFont_){TTF_CloseFont(activeTabFont_);activeTabFont_=nullptr;}
}
