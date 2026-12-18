#pragma once

#include <SDL.h>
#include <algorithm>
#include <cmath>

inline SDL_Point logicalUiSize(int width,int height)
{
    const int shortEdge=std::min(width,height);
    if(shortEdge<720)return {0,0};
    constexpr double base=480;
    return {static_cast<int>(std::lround(width*base/shortEdge)),
            static_cast<int>(std::lround(height*base/shortEdge))};
}

inline void configureUiViewport(SDL_Renderer* renderer)
{
    int width=0,height=0;
    if(SDL_GetRendererOutputSize(renderer,&width,&height)!=0 || width<=0 || height<=0)return;
    const auto desired=logicalUiSize(width,height);
    int currentWidth=0,currentHeight=0;
    SDL_RenderGetLogicalSize(renderer,&currentWidth,&currentHeight);
    if(currentWidth==desired.x && currentHeight==desired.y)return;
    if(SDL_RenderSetLogicalSize(renderer,desired.x,desired.y)==0 && desired.x>0)
        SDL_SetHint(SDL_HINT_RENDER_SCALE_QUALITY,"linear");
}

inline void getUiViewportSize(SDL_Renderer* renderer,int* width,int* height)
{
    SDL_RenderGetLogicalSize(renderer,width,height);
    if(*width<=0 || *height<=0)SDL_GetRendererOutputSize(renderer,width,height);
}
