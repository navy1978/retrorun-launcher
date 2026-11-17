#pragma once
#include "TextRenderer.h"
#include "ThemeFont.h"
#include "UiStyle.h"
#include <filesystem>

// One heading style and position for normal, loading and empty section views.
class SectionHeading {
public:
    ~SectionHeading(){shutdown();}
    bool initialize(){
        if(font_)return true;
        for(const char* path:themeFontCandidates({"/System/Library/Fonts/Supplemental/Arial.ttf","/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf","/usr/share/fonts/TTF/DejaVuSans.ttf","/usr/share/fonts/liberation/LiberationSans-Regular.ttf"}))
            if(std::filesystem::exists(path) && (font_=TTF_OpenFont(path,UiStyle::heading)))return true;
        return false;
    }
    void clear(){text_.clear();}
    void shutdown(){clear();if(font_){TTF_CloseFont(font_);font_=nullptr;}}
    void draw(SDL_Renderer* renderer,int width,std::string_view title,SDL_Color color){
        text_.draw(renderer,font_,title,width/2,navigationHeight(activeThemeMetrics())+UiStyle::heading/2+UiStyle::padding/2,255,width-2*std::max(12,width/32),UiStyle::heading+4,TextAlign::Center,color);
    }
private:
    TTF_Font* font_=nullptr;
    CenteredText text_;
};
