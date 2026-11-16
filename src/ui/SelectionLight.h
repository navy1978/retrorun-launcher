#pragma once
#include "SelectionMotion.h"
#include "TextMotion.h"

// One idle clock for the visible menu layer. Requests go through the existing
// event scheduler; covered layers have their requests discarded by Application.
namespace SelectionLight {
inline SelectionMotion motion;
// Il colore della luce viene dal tema: bianco sui fondi scuri, scuro sui
// fondi chiari (il tema Game Boy), altrimenti la selezione sparirebbe.
inline SDL_Color lightColor{255,255,255,255};
inline void configure(AnimationLevel level,Uint32 now){motion.setLevel(level);motion.selected(now);}
// Chiamato da Application quando applica un tema.
inline void setColor(SDL_Color color){lightColor=color;}
inline void interact(Uint32 now){motion.selected(now);}
inline void reset(){motion.reset();}
inline void phase(SDL_Renderer* renderer,SDL_Rect row,float progress,bool arrow=false){
    if(progress<0 || row.w<=0 || row.h<=0)return;
    SDL_Rect previous,clip=row;const bool clipped=SDL_RenderIsClipEnabled(renderer);SDL_RenderGetClipRect(renderer,&previous);
    if(clipped && !SDL_IntersectRect(&row,&previous,&clip))return;
    SDL_BlendMode blend;SDL_GetRenderDrawBlendMode(renderer,&blend);
    Uint8 r,g,b,a;SDL_GetRenderDrawColor(renderer,&r,&g,&b,&a);
    SDL_RenderSetClipRect(renderer,&clip);SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
    const int half=std::max(5,row.w/16),center=row.x+int(progress*(row.w+2*half))-half;
    const int tip=arrow?std::min(row.w/4,std::clamp(row.h/3,4,16)):0;
    for(int band=0;band<12;++band){
        SDL_SetRenderDrawColor(renderer,lightColor.r,lightColor.g,lightColor.b,
            Uint8(20*(1-std::abs(band-5.5f)/6)));
        SDL_Rect light{center-half+band*2*half/12,row.y,std::max(1,2*half/12+1),row.h};
        SDL_Rect body{row.x,row.y,row.w-tip,row.h},part;
        if(SDL_IntersectRect(&body,&light,&part))SDL_RenderFillRect(renderer,&part);
        for(int x=std::max(light.x,row.x+row.w-tip);tip && x<std::min(light.x+light.w,row.x+row.w);++x){
            const int inset=((x-(row.x+row.w-tip))*row.h)/(2*tip);
            SDL_RenderDrawLine(renderer,x,row.y+inset,x,row.y+row.h-1-inset);
        }
    }
    SDL_SetRenderDrawColor(renderer,r,g,b,a);SDL_SetRenderDrawBlendMode(renderer,blend);SDL_RenderSetClipRect(renderer,clipped?&previous:nullptr);
}
inline void draw(SDL_Renderer* renderer,SDL_Rect row,bool arrow=false){
    const auto now=SDL_GetTicks();phase(renderer,row,motion.sweep(now),arrow);
    const auto delay=motion.nextSweep(now);if(delay)TextMotion::request(now,delay);
}
}
