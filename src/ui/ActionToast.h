#pragma once
#include "TextRenderer.h"
#include "UiStyle.h"
#include "MenuItemVisual.h"
#include "NotificationLayout.h"
#include "NotificationMotion.h"
#include "i18n/Messages.h"

// Last-action notification: one cached label, no queue, focus or background work.
class ActionToast {
public:
    void setThemeColors(const ThemeColors& colors){colors_=colors;clearTextures();}
    void show(std::string_view message,Uint32 now,bool error=false) {
        message_.assign(message);motion_.show(now);error_=error;
    }
    bool update(Uint32 now) {
        return motion_.update(now);
    }
    void setAnimationsEnabled(bool enabled) { motion_.setAnimationsEnabled(enabled); }
    bool isAnimating() const { return motion_.isAnimating(); }
    bool visible() const { return motion_.visible(); }
    void render(SDL_Renderer* renderer,TTF_Font* font,int width,int height) {
        if (!visible() || width<64 || height<96) return;
        const NotificationLayout layout(width,height,400);
        const SDL_Rect panel=layout.panel(width,true,motion_.hiddenFraction());
        UiStyle::overlay(renderer,panel,colors_,error_);
        const int size=std::min(18,panel.h/3),iconX=panel.x+UiStyle::padding;
        const SDL_Rect mark{iconX,panel.y+(panel.h-size)/2,size,size};
        if(error_){
            UiStyle::color(renderer,colors_.heading);
            SDL_RenderDrawLine(renderer,mark.x+size/2,mark.y,mark.x+size/2,mark.y+size*2/3);
            SDL_Rect dot{mark.x+size/2-1,mark.y+size-2,3,3};SDL_RenderFillRect(renderer,&dot);
        }else drawActiveIndicator(renderer,mark,colors_.active);
        const int left=iconX+size+8;
        text_.draw(renderer,font,tr(message_.c_str()),left,panel.y+panel.h/2,255,panel.w-(left-panel.x)-UiStyle::padding,panel.h-12,TextAlign::Left,colors_.text);
    }
    void clearTextures() { text_.clear(); }
private:
    ThemeColors colors_=defaultThemeColors;
    CenteredText text_;
    std::string message_;
    NotificationMotion motion_{2200};
    bool error_=false;
};
