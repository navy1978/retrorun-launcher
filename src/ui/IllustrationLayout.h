#pragma once
#include <SDL.h>
#include <algorithm>
#include <cmath>

// Cached optical bounds determine scale. Very faint distant alpha fringes must
// not shrink the real drawing; all source pixels remain, clipped by the preview.
inline SDL_Rect illustrationRect(SDL_Rect area,SDL_Rect visible,SDL_Rect optical){
    if(area.w<=0 || area.h<=0 || visible.w<=0 || visible.h<=0 || optical.w<=0 || optical.h<=0)return {};
    const float cx=optical.x+optical.w/2.0f,cy=optical.y+optical.h/2.0f;
    const float extentW=std::min(2*std::max(cx-visible.x,visible.x+visible.w-cx),optical.w*1.12f);
    const float extentH=std::min(2*std::max(cy-visible.y,visible.y+visible.h-cy),optical.h*1.12f);
    const float weight=std::sqrt(float(area.w)*area.h*0.65f/(float(optical.w)*optical.h));
    // Normalize visible illustration size, independent of transparent canvas
    // padding or a small drawing inside a large master. The old 1:1 ceiling
    // left compact menu icons much smaller than the rest of the family.
    const float scale=std::min({weight,area.w/extentW,area.h/extentH});
    SDL_Rect result{0,0,std::max(1,int(visible.w*scale)),std::max(1,int(visible.h*scale))};
    result.x=int(area.x+area.w/2.0f-(cx-visible.x)*scale);
    result.y=int(area.y+area.h/2.0f-(cy-visible.y)*scale);
    return result;
}
