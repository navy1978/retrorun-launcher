#pragma once
#include "TextRenderer.h"
#include "NotificationLayout.h"
#include "NotificationMotion.h"
#include "i18n/Messages.h"

// Last-action notification: one cached label, no queue, focus or background work.
class ActionToast {
public:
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
        SDL_SetRenderDrawColor(renderer,12,12,16,255);SDL_RenderFillRect(renderer,&panel);
        SDL_SetRenderDrawColor(renderer,error_?230:195,0,error_?30:25,255);
        SDL_RenderDrawRect(renderer,&panel);
        text_.draw(renderer,font,tr(message_.c_str()),panel.x+panel.w/2,panel.y+panel.h/2,255,panel.w-16,panel.h-12);
    }
    void clearTextures() { text_.clear(); }
private:
    CenteredText text_;
    std::string message_;
    NotificationMotion motion_{2200};
    bool error_=false;
};
