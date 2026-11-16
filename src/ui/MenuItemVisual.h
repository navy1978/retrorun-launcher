#pragma once
#include "ThemeColors.h"
#include "UiStyle.h"
#include "SelectionLight.h"
#include <algorithm>

// Navigation focus and acknowledged configuration state are independent.
// Checks use primitives so every bundled font can display them.
struct MenuItemVisualState { bool focused=false,active=false,enabled=true; };
inline int activeIndicatorWidth(const SDL_Rect& row){return std::max(12,std::min(24,row.h));}
inline void drawActiveIndicator(SDL_Renderer* renderer,const SDL_Rect& box,SDL_Color color){
    const int size=std::max(3,std::min(box.w,box.h)*2/3),x=box.x+(box.w-size)/2,y=box.y+(box.h-size)/2;
    const SDL_Point points[]={{x,y+size/2},{x+size/3,y+size-1},{x+size-1,y}};
    SDL_SetRenderDrawColor(renderer,color.r,color.g,color.b,color.a);
    SDL_RenderDrawLines(renderer,points,3);
    if(size>=8){SDL_Point second[3];for(int i=0;i<3;++i)second[i]={points[i].x,points[i].y+1};SDL_RenderDrawLines(renderer,second,3);}
}
inline void drawMenuItem(SDL_Renderer* renderer,const SDL_Rect& row,MenuItemVisualState state,const ThemeColors& colors){
    // Riga attiva: riempimento d'accento, ma la scritta sopra deve contrastare.
    // Con colors.focus su Pip-Boy il testo verde finiva su verde.
    const auto color=state.focused && state.enabled?UiStyle::selectionFill(colors):colors.row;
    SDL_SetRenderDrawColor(renderer,color.r,color.g,color.b,color.a);SDL_RenderFillRect(renderer,&row);
    if(state.focused && state.enabled)SelectionLight::draw(renderer,row);
    if(state.active) {
        const int size=activeIndicatorWidth(row);
        drawActiveIndicator(renderer,{row.x+row.w-12-size,row.y,size,row.h},state.enabled?colors.active:colors.disabled);
    }
}
