#pragma once
#include "TextRenderer.h"
#include "i18n/Messages.h"

// Last-action notification: one cached label, no queue, focus or background work.
class ActionToast {
public:
    void show(std::string_view message,Uint32 now,bool error=false) {
        message_.assign(message);shown_=now;error_=error;visible_=true;
    }
    bool update(Uint32 now) {
        if (!visible_ || now-shown_<2200) return false;
        visible_=false;return true;
    }
    bool visible() const { return visible_; }
    void render(SDL_Renderer* renderer,TTF_Font* font,int width,int height) {
        if (!visible_ || width<32 || height<72) return;
        const int panelWidth=std::min(400,width-32);
        const SDL_Rect panel{(width-panelWidth)/2,40,panelWidth,28};
        SDL_SetRenderDrawColor(renderer,12,12,16,255);SDL_RenderFillRect(renderer,&panel);
        SDL_SetRenderDrawColor(renderer,error_?230:150,error_?0:150,error_?30:155,255);
        SDL_RenderDrawRect(renderer,&panel);
        text_.draw(renderer,font,tr(message_.c_str()),width/2,panel.y+panel.h/2,255,panel.w-16,20);
    }
    void clearTextures() { text_.clear(); }
private:
    CenteredText text_;
    std::string message_;
    Uint32 shown_=0;
    bool visible_=false,error_=false;
};
