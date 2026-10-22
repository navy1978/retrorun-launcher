#pragma once
#include <SDL.h>
#include <algorithm>
#include <cmath>

// Both rectangles are cached at decode time. Only fully transparent padding is
// omitted; faint visible pixels remain inside the source rectangle and viewport.
inline SDL_Rect illustrationRect(SDL_Rect area,SDL_Rect visible,SDL_Rect optical){
    if(area.w<=0 || area.h<=0 || visible.w<=0 || visible.h<=0 || optical.w<=0 || optical.h<=0)return {};
    const float cx=optical.x+optical.w/2.0f,cy=optical.y+optical.h/2.0f;
    const float extentW=2*std::max(cx-visible.x,visible.x+visible.w-cx);
    const float extentH=2*std::max(cy-visible.y,visible.y+visible.h-cy);
    const float weight=std::sqrt(float(area.w)*area.h*0.65f/(float(optical.w)*optical.h));
    const float scale=std::min({1.0f,weight,area.w/extentW,area.h/extentH});
    SDL_Rect result{0,0,std::max(1,int(visible.w*scale)),std::max(1,int(visible.h*scale))};
    result.x=std::clamp(int(area.x+area.w/2.0f-(cx-visible.x)*scale),area.x,area.x+area.w-result.w);
    result.y=std::clamp(int(area.y+area.h/2.0f-(cy-visible.y)*scale),area.y,area.y+area.h-result.h);
    return result;
}
