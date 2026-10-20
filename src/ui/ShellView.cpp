#include "ShellView.h"
#include "i18n/Messages.h"
#include <algorithm>
#include <filesystem>

namespace {
const char* sections[] = {"SYSTEMS", "FAVORITES", "ACTIVITY", "TOOLS"};
}

bool ShellView::initialize() {
    if (font_) return true;
    for (const char* path : {"/System/Library/Fonts/Supplemental/Arial.ttf",
            "/System/Library/Fonts/Supplemental/Arial Unicode.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/TTF/DejaVuSans.ttf",
            "/usr/share/fonts/liberation/LiberationSans-Regular.ttf"}) {
        if (std::filesystem::exists(path)) font_ = TTF_OpenFont(path,14);
        if (font_) return true;
    }
    return false;
}

void ShellView::renderNavigation(SDL_Renderer* renderer,int width,int height,Navigation::Section section) {
    (void)height;
    const int margin=std::max(12,width/32), cell=(width-2*margin)/4;
    const auto tabRect=[&](int index) { return SDL_Rect{margin+cell*index+2,4,cell-4,28}; };
    const SDL_Rect active=tabRect(static_cast<int>(section));
    // A single page edge opens beneath the active tab. Derive the opening from
    // the existing tab layout so it follows the selection at every output width.
    SDL_SetRenderDrawColor(renderer,235,235,240,255);
    const int pageTop=active.y+active.h-1;
    if (active.x>margin) SDL_RenderDrawLine(renderer,margin,pageTop,active.x-1,pageTop);
    if (active.x+active.w<width-margin)
        SDL_RenderDrawLine(renderer,active.x+active.w,pageTop,width-margin-1,pageTop);
    for (int i=0;i<4;++i) {
        const bool selected=i==static_cast<int>(section);
        const int center=margin+cell*i+cell/2;
        const SDL_Rect tab=tabRect(i);
        if (tab.w>8) {
            if (selected) {
                SDL_SetRenderDrawColor(renderer,195,0,25,255);
                constexpr int insets[]={4,2,1,1};
                SDL_Rect fill[5]={{tab.x,tab.y+4,tab.w,tab.h-4}};
                for (int row=0;row<4;++row)
                    fill[row+1]={tab.x+insets[row],tab.y+row,tab.w-2*insets[row],1};
                SDL_RenderFillRects(renderer,fill,5);
            }
            SDL_SetRenderDrawColor(renderer,235,235,240,255);
            const SDL_Point edge[]={{tab.x+4,tab.y},{tab.x+tab.w-5,tab.y},
                {tab.x+tab.w-3,tab.y+1},{tab.x+tab.w-2,tab.y+2},{tab.x+tab.w-1,tab.y+4},
                {tab.x+tab.w-1,tab.y+tab.h-1},{tab.x,tab.y+tab.h-1},{tab.x,tab.y+4},
                {tab.x+1,tab.y+2},{tab.x+2,tab.y+1},{tab.x+4,tab.y}};
            if (selected) {
                // Draw the two sides and rounded top, leaving the page opening.
                SDL_RenderDrawLines(renderer,edge,6);
                SDL_RenderDrawLines(renderer,edge+6,5);
            } else SDL_RenderDrawLines(renderer,edge,11);
        }
        text_[i].draw(renderer,font_,tr(sections[i]),center,18,selected?255:210,cell-12);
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
        toolsInitialized_=true; // Attempt font/theme discovery only once, even if unavailable.
        tools_.resize(5);
        tools_[0].name="settings";
        tools_[1].name="about";
        tools_[2].name="logs";
        tools_[3].name="scripts";
        tools_[4].name="file-manager";
        toolsList_.setSystems(&tools_);
    }
    // Keep translated text fallbacks for missing theme assets.
    tools_[0].fullName=tr("Settings");
    tools_[1].fullName=tr("About");
    tools_[2].fullName=tr("Logs");
    tools_[3].fullName=tr("Scripts");
    tools_[4].fullName=tr("File Manager");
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
}
