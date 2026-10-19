#include "ShellView.h"
#include <algorithm>
#include <filesystem>

namespace {
// English message IDs are kept together pending the gettext catalog rollout.
const std::string sections[] = {"SYSTEMS", "FAVORITES", "ACTIVITY", "TOOLS"};
const std::string tools[] = {"Settings", "About"};
const std::string unavailable[] = {"Favorites are not available yet.", "Activity is not available yet."};
}

bool ShellView::initialize() {
    if (font_) return true;
    for (const char* path : {"/System/Library/Fonts/Supplemental/Arial.ttf",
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
    for (int i=0;i<4;++i) {
        const bool selected=i==static_cast<int>(section);
        const int center=margin+cell*i+cell/2;
        if (selected) {
            SDL_SetRenderDrawColor(renderer,195,0,25,255);
            SDL_Rect highlight{margin+cell*i+2,4,cell-4,28};
            SDL_RenderFillRect(renderer,&highlight);
        }
        text_[i].draw(renderer,font_,sections[i],center,18,selected?255:150,cell-12);
    }
}

void ShellView::renderSection(SDL_Renderer* renderer,int width,int height,Navigation::Section section) {
    if (section!=Navigation::Section::Tools) {
        if (section==Navigation::Section::Favorites || section==Navigation::Section::Activity)
            text_[5].draw(renderer,font_,unavailable[static_cast<int>(section)-1],width/2,height/2,160,width-32);
        return;
    }
    const int panel=std::max(1,std::min(360,width-32));
    for (int row=0;row<2;++row) {
        SDL_Rect rect{(width-panel)/2,70+row*34,panel,30};
        SDL_SetRenderDrawColor(renderer,row==selectedTool_?195:30,row==selectedTool_?0:30,row==selectedTool_?25:30,255);
        SDL_RenderFillRect(renderer,&rect);
        text_[6+row].draw(renderer,font_,tools[row],width/2,rect.y+15,255,panel-16);
    }
}
void ShellView::clearTextures() { for (auto& text:text_) text.clear(); }
void ShellView::shutdown() {
    clearTextures();
    if (font_) { TTF_CloseFont(font_); font_=nullptr; }
}
