#pragma once
#include "ThemeColors.h"
#include "ThemeMetrics.h"
#include "SelectionLight.h"
#include <SDL_ttf.h>
#include <algorithm>

// Native theme defaults: one hierarchy for existing SDL views, no new engine.
namespace UiStyle {
inline int& heading=activeThemeMetrics().heading;
inline int& menu=activeThemeMetrics().menu;
inline int& secondary=activeThemeMetrics().secondary;
inline int& footer=activeThemeMetrics().footer;
inline int& log=activeThemeMetrics().log;
inline int& padding=activeThemeMetrics().padding;
inline int& rowGap=activeThemeMetrics().rowGap;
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
// Standard restart/power outlines, drawn in the same bounded icon gutter.
inline void actionIcon(SDL_Renderer* renderer,SDL_Rect bounds,bool restart,const ThemeColors& colors){
    color(renderer,colors.text);
    const int cx=bounds.x+bounds.w/2,cy=bounds.y+bounds.h/2,r=std::max(1,std::min(bounds.w,bounds.h)/2-3);
    constexpr SDL_Point restartArc[]={{8,5},{4,9},{-2,10},{-7,7},{-10,2},{-9,-4},{-5,-8},{0,-10},{6,-8},{9,-4},{10,0}};
    constexpr SDL_Point powerArc[]={{-6,-8},{-9,-4},{-10,1},{-8,6},{-4,9},{1,10},{6,8},{9,4},{10,-1},{8,-6},{6,-8}};
    SDL_Point points[12];const auto* arc=restart?restartArc:powerArc;const int count=11;
    for(int i=0;i<count;++i)points[i]={cx+arc[i].x*r/10,cy+arc[i].y*r/10};
    SDL_RenderDrawLines(renderer,points,count);
    if(restart){
        const SDL_Point arrow[]={{cx+6*r/10,cy-4*r/10},{cx+10*r/10,cy},{cx+14*r/10,cy-4*r/10}};
        SDL_RenderDrawLines(renderer,arrow,3);
    }else SDL_RenderDrawLine(renderer,cx,cy-r,cx,cy);
}
inline void dialog(SDL_Renderer* renderer,SDL_Rect panel,const ThemeColors& colors){
    color(renderer,colors.panel);SDL_RenderFillRect(renderer,&panel);
    color(renderer,colors.separator);SDL_RenderDrawRect(renderer,&panel);
}
}
