#pragma once
#include <SDL.h>
#include <algorithm>
#include <string>
// Small native illustration, matching the red technical outlines. Coordinates
// are relative to the illustration bounds; no raster decode or texture cache.
inline bool drawStorageCard(SDL_Renderer* renderer,const std::string& name,SDL_Rect area,SDL_Color color){
    if(name!="storage-sd1"&&name!="storage-sd2")return false;
    const int h=std::max(1,int(std::min(float(area.h)*.90f,float(area.w)*1.25f))),w=std::max(1,h*3/4);
    const int x=area.x+(area.w-w)/2,y=area.y+(area.h-h)/2;
    const auto point=[&](int px,int py){return SDL_Point{x+w*px/100,y+h*py/100};};
    SDL_SetRenderDrawColor(renderer,color.r,color.g,color.b,255);
    for(int inset=0;inset<2;++inset){
        SDL_Point outline[]={point(4,24),point(27,2),point(94,2),point(98,6),point(98,96),point(94,99),point(7,99),point(3,95),point(3,25)};
        for(auto& p:outline){p.x+=inset;p.y+=inset;}SDL_RenderDrawLines(renderer,outline,9);
    }
    SDL_Rect label{x+w*18/100,y+h*41/100,w*65/100,h*39/100};SDL_RenderDrawRect(renderer,&label);
    for(int i=0;i<6;++i){const int px=x+w*(31+i*10)/100;SDL_RenderDrawLine(renderer,px,y+h*6/100,px,y+h*24/100);}
    const int number=name=="storage-sd1"?1:2;
    auto a=point(42,52),b=point(61,52),c=point(61,61),d=point(42,61),e=point(42,71),f=point(61,71);
    if(number==1)SDL_RenderDrawLine(renderer,b.x,b.y,f.x,f.y);
    else{SDL_Point two[]={a,b,c,d,e,f};SDL_RenderDrawLines(renderer,two,6);}
    return true;
}
