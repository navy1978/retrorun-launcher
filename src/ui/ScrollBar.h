#pragma once
#include "ThemeColors.h"
#include <SDL.h>
#include <algorithm>
#include <cstdint>

// One indicator for item windows and pixel viewports. All units must match.
// No textures, allocation or polling; callers reserve its gutter in their layout.
namespace ScrollBar {
inline int thickness(int width){return std::clamp(width/160,3,5);}
inline int subduedThickness(int width){return std::clamp(width/320,1,3);}
inline constexpr int gap=5;
inline SDL_Rect thumb(SDL_Rect track,std::int64_t total,std::int64_t visible,std::int64_t offset){
    if(track.w<=0 || track.h<=0 || visible<=0 || total<=visible)return {track.x,track.y,0,0};
    const int height=std::clamp<int>(static_cast<int>(track.h*visible/total),std::min(10,track.h),track.h);
    offset=std::clamp<std::int64_t>(offset,0,total-visible);
    return {track.x,track.y+static_cast<int>((track.h-height)*offset/(total-visible)),track.w,height};
}
inline void draw(SDL_Renderer* renderer,SDL_Rect track,std::int64_t total,std::int64_t visible,std::int64_t offset,const ThemeColors& colors,bool subdued=false){
    const auto handle=thumb(track,total,visible,offset);if(!handle.w)return;
    SDL_BlendMode blend;SDL_GetRenderDrawBlendMode(renderer,&blend);
    SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
    SDL_SetRenderDrawColor(renderer,colors.separator.r,colors.separator.g,colors.separator.b,100);SDL_RenderFillRect(renderer,&track);
    const auto color=subdued?colors.label:colors.text;
    SDL_SetRenderDrawColor(renderer,color.r,color.g,color.b,150);SDL_RenderFillRect(renderer,&handle);
    SDL_SetRenderDrawBlendMode(renderer,blend);
}
}
