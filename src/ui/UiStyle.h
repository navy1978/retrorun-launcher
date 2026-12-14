#pragma once
#include "ThemeColors.h"
#include "ThemeMetrics.h"
#include "SelectionLight.h"
#include <SDL_ttf.h>
#include <algorithm>
#include <cmath>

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
inline void roundedRect(SDL_Renderer* renderer,const SDL_Rect& bounds,SDL_Color fill,const SDL_Color* border=nullptr){
    if(bounds.w<=0 || bounds.h<=0)return;
    const int radius=std::min({12,(bounds.w-1)/2,(bounds.h-1)/2});
    SDL_BlendMode previous;
    SDL_GetRenderDrawBlendMode(renderer,&previous);
    if(fill.a<255 || (border && border->a<255))SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
    color(renderer,fill);
    const SDL_Rect middle{bounds.x,bounds.y+radius,bounds.w,bounds.h-2*radius};
    SDL_RenderFillRect(renderer,&middle);
    const auto insetAt=[radius](int line){
        const double dy=radius-line-0.5;
        return radius-static_cast<int>(std::sqrt(radius*radius-dy*dy));
    };
    const int right=bounds.x+bounds.w-1,bottom=bounds.y+bounds.h-1;
    for(int line=0;line<radius;++line){
        const int inset=insetAt(line);
        SDL_RenderDrawLine(renderer,bounds.x+inset,bounds.y+line,right-inset,bounds.y+line);
        SDL_RenderDrawLine(renderer,bounds.x+inset,bottom-line,right-inset,bottom-line);
    }
    if(border){
        color(renderer,*border);
        if(radius==0)SDL_RenderDrawRect(renderer,&bounds);
        else{
            SDL_RenderDrawLine(renderer,bounds.x,bounds.y+radius,bounds.x,bottom-radius);
            SDL_RenderDrawLine(renderer,right,bounds.y+radius,right,bottom-radius);
            const int topInset=insetAt(0);
            SDL_RenderDrawLine(renderer,bounds.x+topInset,bounds.y,right-topInset,bounds.y);
            SDL_RenderDrawLine(renderer,bounds.x+topInset,bottom,right-topInset,bottom);
            for(int line=1;line<radius;++line){
                const int inset=insetAt(line),previousInset=insetAt(line-1);
                for(int y:{bounds.y+line,bottom-line}){
                    SDL_RenderDrawLine(renderer,bounds.x+inset,y,bounds.x+previousInset,y);
                    SDL_RenderDrawLine(renderer,right-previousInset,y,right-inset,y);
                }
            }
        }
    }
    SDL_SetRenderDrawBlendMode(renderer,previous);
}
inline SDL_Rect detailCard(SDL_Renderer* renderer,SDL_Rect bounds,const ThemeColors& colors,Uint8 opacity=221){
    auto fill=colors.panel;fill.a=opacity;
    roundedRect(renderer,bounds,fill);
    const int pad=std::max(0,std::min({6,bounds.w/4,bounds.h/4}));
    return {bounds.x+pad,bounds.y+pad,bounds.w-2*pad,bounds.h-2*pad};
}
inline void progress(SDL_Renderer* renderer,SDL_Rect track,int percent,const ThemeColors& colors,bool critical=false){
    if(track.w<=0 || track.h<=0)return;
    color(renderer,colors.track);SDL_RenderFillRect(renderer,&track);
    track.w=static_cast<int>(static_cast<long long>(track.w)*std::clamp(percent,0,100)/100);
    if(track.w>0){color(renderer,critical?colors.heading:colors.active);SDL_RenderFillRect(renderer,&track);}
}
inline constexpr int statusMeterHeight=12;
inline void statusMeter(SDL_Renderer* renderer,const SDL_Rect& bounds,int percent,const ThemeColors& colors,
                        bool critical=false){
    if(bounds.w<5 || bounds.h<5)return;
    color(renderer,colors.label);
    SDL_RenderDrawRect(renderer,&bounds);
    progress(renderer,{bounds.x+2,bounds.y+2,bounds.w-4,bounds.h-4},percent,colors,critical);
}
inline void overlay(SDL_Renderer* renderer,const SDL_Rect& panel,const ThemeColors& colors,bool error=false){
    const auto border=error?colors.heading:colors.active;
    roundedRect(renderer,panel,colors.overlay,&border);
}
// Riempiemento della riga selezionata: l'accento del tema. Se l'accento e'
// troppo vicino al fondo (tema spento), si scurisce/schiarisce quel tanto che
// basta perche' la riga si veda.
inline SDL_Color selectionFill(const ThemeColors& colors){
    const auto lum=[](SDL_Color c){return (int(c.r)*299+int(c.g)*587+int(c.b)*114)/1000;};
    SDL_Color fill=colors.focus;
    const int diff=std::abs(lum(fill)-lum(colors.background));
    if(diff<40){
        const bool darkBg=lum(colors.background)<128;
        const int target=darkBg?std::min(255,lum(colors.background)+70):std::max(0,lum(colors.background)-70);
        const int from=std::max(1,lum(fill));
        fill.r=Uint8(std::clamp(int(fill.r)*target/from,0,255));
        fill.g=Uint8(std::clamp(int(fill.g)*target/from,0,255));
        fill.b=Uint8(std::clamp(int(fill.b)*target/from,0,255));
    }
    // Resolve 78% opacity against the shared background once. Rendering the
    // resulting color is independent of SDL blend state, and ink sees the
    // same effective fill in every view (including previews and menus).
    constexpr unsigned opacity=200;
    fill.r=Uint8((unsigned(fill.r)*opacity+unsigned(colors.background.r)*(255-opacity)+127)/255);
    fill.g=Uint8((unsigned(fill.g)*opacity+unsigned(colors.background.g)*(255-opacity)+127)/255);
    fill.b=Uint8((unsigned(fill.b)*opacity+unsigned(colors.background.b)*(255-opacity)+127)/255);
    return fill;
}
// Inchiostro della riga selezionata: bianco o nero, quello che contrasta di
// piu' col riempimento. Non dipende dal tema, quindi si legge sempre.
inline SDL_Color selectionInk(const ThemeColors& colors){
    const SDL_Color fill=selectionFill(colors);
    const int l=(int(fill.r)*299+int(fill.g)*587+int(fill.b)*114)/1000;
    return l>140?SDL_Color{0,0,0,255}:SDL_Color{255,255,255,255};
}
inline SDL_Color selectionValueInk(const ThemeColors& colors,SDL_Color preferred){
    const auto lum=[](SDL_Color c){return (int(c.r)*299+int(c.g)*587+int(c.b)*114)/1000;};
    return std::abs(lum(preferred)-lum(selectionFill(colors)))>=70?preferred:selectionInk(colors);
}
inline void listFocus(SDL_Renderer* renderer,const SDL_Rect& row,const ThemeColors& colors,int accentWidth){
    // La riga selezionata si riempie con l'accento del tema: e' un colore
    // saturo, quindi si stacca dal fondo su ogni tema. Il testo della riga
    // viene ricolorato da selectionInk() per restare sempre leggibile.
    color(renderer,selectionFill(colors));
    const int tip=std::min(row.w/4,std::clamp(row.h/3,4,16));
    SDL_Rect body=row;body.w-=tip;SDL_RenderFillRect(renderer,&body);
    for(int x=0;x<tip;++x){
        const int inset=(x*row.h)/(2*std::max(1,tip));
        SDL_RenderDrawLine(renderer,body.x+body.w+x,row.y+inset,body.x+body.w+x,row.y+row.h-1-inset);
    }
    // La barretta di accento era colors.focus: ora il fondo e' gia' quello,
    // quindi si disegna con l'inchiostro (o col testo del tema se serve).
    SDL_Rect accent{row.x,row.y,std::max(1,accentWidth),row.h};
    color(renderer,selectionInk(colors));SDL_RenderFillRect(renderer,&accent);
}
enum class ActionIcon { Settings, Restart, Power };
inline void actionIcon(SDL_Renderer* renderer,SDL_Rect bounds,ActionIcon icon,SDL_Color ink){
    color(renderer,ink);
    const int cx=bounds.x+bounds.w/2,cy=bounds.y+bounds.h/2,r=std::max(1,std::min(bounds.w,bounds.h)/2-3);
    if(icon==ActionIcon::Settings){
        constexpr SDL_Point gear[]={
            {-3,-10},{3,-10},{3,-7},{6,-6},{8,-8},{10,-5},{8,-3},{8,2},
            {10,4},{8,8},{5,6},{3,8},{3,10},{-3,10},{-3,8},{-6,6},
            {-8,8},{-10,4},{-8,2},{-8,-3},{-10,-5},{-8,-8},{-6,-6},{-3,-7},{-3,-10}
        };
        SDL_Point outline[sizeof gear/sizeof gear[0]];
        for(std::size_t i=0;i<sizeof gear/sizeof gear[0];++i)
            outline[i]={cx+gear[i].x*r/10,cy+gear[i].y*r/10};
        SDL_RenderDrawLines(renderer,outline,sizeof outline/sizeof outline[0]);
        const int hub=std::max(1,r/3);
        const SDL_Point center[]={{cx,cy-hub},{cx+hub,cy},{cx,cy+hub},{cx-hub,cy},{cx,cy-hub}};
        SDL_RenderDrawLines(renderer,center,5);
        return;
    }
    const bool restart=icon==ActionIcon::Restart;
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
inline SDL_Rect positionTag(SDL_Renderer* renderer,const SDL_Rect& bounds,const ThemeColors& colors){
    const SDL_Color edge{colors.focus.r,colors.focus.g,colors.focus.b,155};
    const SDL_Color fill{colors.focus.r,colors.focus.g,colors.focus.b,42};
    roundedRect(renderer,bounds,fill,&edge);
    return {bounds.x+5,bounds.y,std::max(1,bounds.w-10),bounds.h};
}
inline void dialog(SDL_Renderer* renderer,SDL_Rect panel,const ThemeColors& colors){
    roundedRect(renderer,panel,colors.panel,&colors.separator);
}
}
