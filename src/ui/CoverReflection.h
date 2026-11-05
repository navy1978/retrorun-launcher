#pragma once
#include <SDL.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

// Selected-cover decoration. The owner supplies visible time; no textures,
// timers or allocations, and no work while hidden or between glints.
class CoverReflection {
public:
    explicit CoverReflection(std::uint32_t seed=SDL_GetTicks()^0x71b439ad):random_(seed?seed:1){}
    void setEnabled(bool value){if(enabled_!=value){enabled_=value;reset();}}
    void reset(){primed_=false;moving_=false;phase_=0;wait_=3.f+random(5000)/1000.f;}
    bool update(Uint32 now,bool visible){
        if(!enabled_ || !visible || !available_){primed_=false;return false;}
        const float delta=primed_?std::min((now-tick_)/1000.f,.1f):0.f;tick_=now;primed_=true;
        if(moving_){phase_+=delta/duration_;if(phase_>=1){moving_=false;phase_=0;wait_=6.f+random(10000)/1000.f;}return true;}
        wait_-=delta;if(wait_>0)return false;
        moving_=true;duration_=1.2f+random(800)/1000.f;phase_=0;return true;
    }
    bool moving()const{return enabled_ && moving_;}
    void available(bool value){if(available_!=value){available_=value;reset();}}
    void draw(SDL_Renderer* renderer,const SDL_Rect& picture)const{
        if(!moving() || picture.w<=0 || picture.h<=0)return;
        SDL_Rect previous{},clip=picture;const bool clipped=SDL_RenderIsClipEnabled(renderer);SDL_RenderGetClipRect(renderer,&previous);
        if(clipped && !SDL_IntersectRect(&picture,&previous,&clip))return;
        SDL_BlendMode mode;SDL_GetRenderDrawBlendMode(renderer,&mode);Uint8 r,g,b,a;SDL_GetRenderDrawColor(renderer,&r,&g,&b,&a);
        SDL_RenderSetClipRect(renderer,&clip);SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
        const int width=std::max(3,picture.w/10);
        const float centre=(-.25f+2.5f*phase_)*picture.w;
        for(int band=-width;band<=width;++band){
            const auto alpha=static_cast<Uint8>(32.f*(1.f-std::abs(float(band))/width));
            SDL_SetRenderDrawColor(renderer,255,255,255,alpha);
            // Use scanline pixels rather than translated Bresenham lines:
            // portrait covers would otherwise show overlap/gaps in the glint.
            std::array<SDL_Rect,128> pixels;
            for(int first=0;first<picture.h;first+=pixels.size()){
                const int count=std::min<int>(pixels.size(),picture.h-first);
                for(int row=0;row<count;++row){const int y=first+row;pixels[row]={picture.x+static_cast<int>(centre)-y*picture.w/picture.h+band,picture.y+y,1,1};}
                SDL_RenderFillRects(renderer,pixels.data(),count);
            }
        }
        SDL_RenderSetClipRect(renderer,clipped?&previous:nullptr);SDL_SetRenderDrawColor(renderer,r,g,b,a);SDL_SetRenderDrawBlendMode(renderer,mode);
    }
private:
    unsigned random(unsigned limit){random_^=random_<<13;random_^=random_>>17;random_^=random_<<5;return random_%limit;}
    std::uint32_t random_;bool enabled_=false,available_=false,primed_=false,moving_=false;
    Uint32 tick_=0;float phase_=0,wait_=4,duration_=1.5;
};
