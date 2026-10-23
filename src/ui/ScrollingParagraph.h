#pragma once
#include "TextRenderer.h"
#include "TextWrap.h"
#include "ScrollBar.h"
#include <deque>

// Wrap only when content/font/width changes; rasterize visible lines once.
class ScrollingParagraph {
public:
    void clear(){lines_.clear();textures_.clear();text_.clear();font_=nullptr;width_=0;}
    void draw(SDL_Renderer* renderer,TTF_Font* font,std::string_view text,SDL_Rect bounds,
              SDL_Color color,Uint32 now=SDL_GetTicks(),const ThemeColors& palette=defaultThemeColors){
        if(!font || text.empty() || bounds.w<=0 || bounds.h<=0)return;
        const int bar=ScrollBar::thickness(bounds.w);
        const SDL_Rect track{bounds.x+bounds.w-bar,bounds.y,bar,bounds.h};
        bounds.w=std::max(1,bounds.w-bar-ScrollBar::gap);
        if(font_!=font || width_!=bounds.w || std::string_view(text_)!=text){
            clear();font_=font;width_=bounds.w;text_.assign(text);started_=now;
            lines_=wrapTextLines(font,text,bounds.w,256);textures_.resize(lines_.size());
            lineHeight_=std::max(1,TTF_FontLineSkip(font));
        }
        const int overflow=static_cast<int>(lines_.size())*lineHeight_-bounds.h;
        const auto motion=TextMotion::position(overflow,now-started_,12);
        if(overflow>0)TextMotion::request(now,motion.delay);
        SDL_Rect oldClip;SDL_RenderGetClipRect(renderer,&oldClip);
        const bool clipped=SDL_RenderIsClipEnabled(renderer);
        SDL_Rect clip=bounds;if(clipped && !SDL_IntersectRect(&bounds,&oldClip,&clip))return;
        SDL_RenderSetClipRect(renderer,&clip);
        const int first=motion.offset/lineHeight_;
        for(int i=first;i<static_cast<int>(lines_.size());++i){
            const int y=bounds.y+i*lineHeight_-motion.offset;if(y>=bounds.y+bounds.h)break;
            textures_[i].draw(renderer,font,lines_[i],bounds.x,y+lineHeight_/2,255,bounds.w,0,TextAlign::Left,color,now);
        }
        SDL_RenderSetClipRect(renderer,clipped?&oldClip:nullptr);
        ScrollBar::draw(renderer,track,static_cast<int>(lines_.size())*lineHeight_,bounds.h,motion.offset,palette);
    }
private:
    std::string text_;std::vector<std::string> lines_;std::deque<CenteredText> textures_;
    TTF_Font* font_=nullptr;int width_=0,lineHeight_=0;Uint32 started_=0;
};
