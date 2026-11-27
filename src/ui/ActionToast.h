#pragma once
#include "TextRenderer.h"
#include "UiStyle.h"
#include "MenuItemVisual.h"
#include "NotificationLayout.h"
#include "NotificationMotion.h"
#include "i18n/Messages.h"
#include <deque>

// Display one message at a time and let long labels scroll once.
class ActionToast {
public:
    void setThemeColors(const ThemeColors& colors){colors_=colors;clearTextures();}
    void show(std::string_view message,Uint32 now,bool error=false) {
        Message next{tr(std::string(message).c_str()),error};
        if(next.text.empty())return;
        const auto same=[&](const Message& item){return item.text==next.text && item.error==next.error;};
        if(visible()){
            if(!same(current_) && std::none_of(pending_.begin(),pending_.end(),same))
                pending_.push_back(std::move(next));
            return;
        }
        begin(std::move(next),now);
    }
    bool update(Uint32 now) {
        now_=now;
        const bool changed=motion_.update(now);
        if(!visible() && !pending_.empty()){
            begin(std::move(pending_.front()),now);
            pending_.pop_front();
            return true;
        }
        return changed;
    }
    void setAnimationsEnabled(bool enabled) { motion_.setAnimationsEnabled(enabled); }
    bool isAnimating() const { return motion_.isAnimating(); }
    bool visible() const { return motion_.visible(); }
    void render(SDL_Renderer* renderer,TTF_Font* font,int width,int height) {
        if (!visible() || width<64 || height<96) return;
        const NotificationLayout layout(width,height,400);
        const int size=std::min(18,layout.panelHeight/3);
        const int textWidth=std::max(1,layout.panelWidth-2*UiStyle::padding-size-8);
        if(font && (layoutFont_!=font || layoutWidth_!=textWidth)){
            int labelWidth=0;
            TTF_SizeUTF8(font,current_.text.c_str(),&labelWidth,nullptr);
            const Uint32 duration=TextMotion::oneWayDuration(labelWidth-textWidth);
            motion_.setLifetime(std::max(minimumLifetime,duration+180));
            motion_.show(now_);
            layoutFont_=font;
            layoutWidth_=textWidth;
        }
        const SDL_Rect panel=layout.panel(width,true,motion_.hiddenFraction());
        UiStyle::overlay(renderer,panel,colors_,current_.error);
        const int iconX=panel.x+UiStyle::padding;
        const SDL_Rect mark{iconX,panel.y+(panel.h-size)/2,size,size};
        if(current_.error){
            UiStyle::color(renderer,colors_.heading);
            SDL_RenderDrawLine(renderer,mark.x+size/2,mark.y,mark.x+size/2,mark.y+size*2/3);
            SDL_Rect dot{mark.x+size/2-1,mark.y+size-2,3,3};SDL_RenderFillRect(renderer,&dot);
        }else drawActiveIndicator(renderer,mark,colors_.active);
        const int left=iconX+size+8;
        text_.draw(renderer,font,current_.text,left,panel.y+panel.h/2,255,textWidth,panel.h-12,TextAlign::Left,colors_.text,now_,false);
    }
    void clearTextures() { text_.clear(); layoutFont_=nullptr; }
private:
    struct Message { std::string text; bool error=false; };
    static constexpr Uint32 minimumLifetime=4000;
    void begin(Message message,Uint32 now){
        current_=std::move(message);
        now_=now;
        clearTextures();
        motion_.setLifetime(minimumLifetime);
        motion_.show(now);
    }
    ThemeColors colors_=defaultThemeColors;
    CenteredText text_;
    Message current_;
    std::deque<Message> pending_;
    TTF_Font* layoutFont_=nullptr;
    int layoutWidth_=0;
    Uint32 now_=0;
    NotificationMotion motion_{minimumLifetime};
};
