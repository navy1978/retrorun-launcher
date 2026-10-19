#pragma once
#include <SDL.h>
#include <algorithm>

inline SDL_Rect drawFramedImage(SDL_Renderer* renderer, SDL_Texture* texture, const SDL_Rect& bounds,
                                bool framed = true)
{
    int width=0,height=0;
    if (!texture || SDL_QueryTexture(texture,nullptr,nullptr,&width,&height)!=0 || width<=0 || height<=0)
        return {bounds.x,bounds.y,0,0};
    const float scale=std::min(static_cast<float>(bounds.w)/width,static_cast<float>(bounds.h)/height);
    SDL_Rect dest{0,bounds.y,static_cast<int>(width*scale),static_cast<int>(height*scale)};
    dest.x=bounds.x+(bounds.w-dest.w)/2;
    if (framed) {
        SDL_Rect frame{dest.x-2,dest.y-2,dest.w+4,dest.h+4};
        SDL_SetRenderDrawColor(renderer,150,150,155,255);
        SDL_RenderDrawRect(renderer,&frame);
    }
    SDL_RenderCopy(renderer,texture,nullptr,&dest);
    return dest;
}
