#include "ShellView.h"
#include "i18n/Messages.h"
#include <algorithm>
#include <filesystem>

namespace {
const char* sections[] = {"SYSTEMS", "FAVORITES", "ACTIVITY", "TOOLS"};
const char* tools[] = {"Settings", "About", "Logs"};
}

bool ShellView::initialize() {
    if (font_) return true;
    for (const char* path : {"/System/Library/Fonts/Supplemental/Arial.ttf",
            "/System/Library/Fonts/Supplemental/Arial Unicode.ttf",
            "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf", "/usr/share/fonts/TTF/DejaVuSans.ttf",
            "/usr/share/fonts/liberation/LiberationSans-Regular.ttf"}) {
        if (std::filesystem::exists(path)) font_ = TTF_OpenFont(path,14);
        if (font_) { fontPath_=path; return true; }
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
    if (!toolsFontAttempted_) {
        toolsFontAttempted_=true;
        toolsFont_=TTF_OpenFont(fontPath_.c_str(),20); // Same face and point size as game titles.
    }
    const int panel=std::max(1,std::min(360,width-32));
    for (int row=0;row<3;++row) {
        SDL_Rect rect{(width-panel)/2,70+row*34,panel,30};
        SDL_SetRenderDrawColor(renderer,row==selectedTool_?195:30,row==selectedTool_?0:30,row==selectedTool_?25:30,255);
        SDL_RenderFillRect(renderer,&rect);
        text_[6+row].draw(renderer,toolsFont_,tr(tools[row]),rect.x+12,rect.y+15,255,panel-24,0,TextAlign::Left);
    }
}
void ShellView::clearTextures() { toast_.clearTextures(); footer_.clear(); for (auto& text:text_) text.clear(); }
void ShellView::shutdown() {
    clearTextures();
    if (toolsFont_) { TTF_CloseFont(toolsFont_); toolsFont_=nullptr; }
    toolsFontAttempted_=false;
    if (font_) { TTF_CloseFont(font_); font_=nullptr; }
}
