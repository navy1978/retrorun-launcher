#pragma once
#include "TextRenderer.h"
#include "UiStyle.h"
#include "i18n/Messages.h"

// A palette preview uses the same selection primitives as the real UI, without
// applying a theme, writing preferences or reading screenshot files on focus.
class ThemePreview {
    CenteredText heading_,selected_,other_,caption_;
public:
    void clear(){heading_.clear();selected_.clear();other_.clear();caption_.clear();}
    void draw(SDL_Renderer* renderer,TTF_Font* font,SDL_Rect area,const ThemeColors& colors){
        UiStyle::color(renderer,colors.background);SDL_RenderFillRect(renderer,&area);
        UiStyle::color(renderer,colors.separator);SDL_RenderDrawRect(renderer,&area);
        const int pad=8,line=std::max(16,(area.h-3*pad)/6);
        heading_.draw(renderer,font,tr("Preview"),area.x+pad,area.y+pad+line/2,255,area.w-2*pad,line,TextAlign::Left,colors.heading);
        SDL_Rect row{area.x+pad,area.y+pad+line*2,area.w-2*pad,line};
        UiStyle::color(renderer,UiStyle::selectionFill(colors));SDL_RenderFillRect(renderer,&row);
        selected_.draw(renderer,font,tr("Settings"),row.x+4,row.y+row.h/2,255,row.w-8,row.h,TextAlign::Left,UiStyle::selectionInk(colors));
        other_.draw(renderer,font,tr("Games"),row.x+4,row.y+line+row.h/2,255,row.w-8,row.h,TextAlign::Left,colors.text);
        const SDL_Color swatches[]={colors.focus,colors.active,colors.text,colors.label};
        for(int i=0;i<4;++i){SDL_Rect chip{row.x+i*row.w/4,area.y+area.h-pad-line*2,std::max(1,row.w/4-3),line};UiStyle::color(renderer,swatches[i]);SDL_RenderFillRect(renderer,&chip);}
        caption_.draw(renderer,font,tr("A: Apply"),area.x+pad,area.y+area.h-pad-line/2,255,area.w-2*pad,line,TextAlign::Left,colors.label);
    }
};
