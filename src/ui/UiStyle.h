#pragma once
#include "ThemeColors.h"
#include <SDL_ttf.h>
#include <algorithm>

// Native theme defaults: one hierarchy for existing SDL views, no new engine.
namespace UiStyle {
inline constexpr int heading=24,menu=20,secondary=17,footer=14,log=16;
inline constexpr int padding=12,rowGap=3;
inline void color(SDL_Renderer* renderer,SDL_Color value){SDL_SetRenderDrawColor(renderer,value.r,value.g,value.b,value.a);}
inline void progress(SDL_Renderer* renderer,SDL_Rect track,int percent,const ThemeColors& colors,bool critical=false){
    if(track.w<=0 || track.h<=0)return;
    color(renderer,colors.track);SDL_RenderFillRect(renderer,&track);
    track.w=static_cast<int>(static_cast<long long>(track.w)*std::clamp(percent,0,100)/100);
    if(track.w>0){color(renderer,critical?colors.heading:colors.active);SDL_RenderFillRect(renderer,&track);}
}
inline void overlay(SDL_Renderer* renderer,const SDL_Rect& panel,const ThemeColors& colors,bool error=false){
    color(renderer,colors.overlay);SDL_RenderFillRect(renderer,&panel);
    color(renderer,colors.separator);SDL_RenderDrawRect(renderer,&panel);
    color(renderer,error?colors.heading:colors.active);
    SDL_RenderDrawLine(renderer,panel.x+1,panel.y,panel.x+panel.w-2,panel.y);
}
inline void listFocus(SDL_Renderer* renderer,const SDL_Rect& row,const ThemeColors& colors,int accentWidth){
    color(renderer,colors.selectedRow);
    const int tip=std::min(row.w/4,std::clamp(row.h/3,4,16));
    SDL_Rect body=row;body.w-=tip;SDL_RenderFillRect(renderer,&body);
    for(int x=0;x<tip;++x){
        const int inset=(x*row.h)/(2*std::max(1,tip));
        SDL_RenderDrawLine(renderer,body.x+body.w+x,row.y+inset,body.x+body.w+x,row.y+row.h-1-inset);
    }
    SDL_Rect accent{row.x,row.y,std::max(1,accentWidth),row.h};color(renderer,colors.focus);SDL_RenderFillRect(renderer,&accent);
}
inline void dialog(SDL_Renderer* renderer,SDL_Rect panel,const ThemeColors& colors){
    color(renderer,colors.panel);SDL_RenderFillRect(renderer,&panel);
    color(renderer,colors.separator);SDL_RenderDrawRect(renderer,&panel);
}
}
