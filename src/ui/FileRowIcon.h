#pragma once
#include <SDL.h>
#include "MenuItemVisual.h"
enum class FileRowIcon { File, Folder, Marked };
inline void drawFileRowIcon(SDL_Renderer* renderer,SDL_Rect box,FileRowIcon kind,const ThemeColors& colors){
    const int size=std::max(8,std::min(box.w,box.h)*3/4);
    const int x=box.x+(box.w-size)/2,y=box.y+(box.h-size)/2;
    const auto color=kind==FileRowIcon::Marked?colors.active:colors.text;
    SDL_SetRenderDrawColor(renderer,color.r,color.g,color.b,color.a);
    if(kind==FileRowIcon::Folder){
        SDL_Rect body{x,y+size/4,size,size*2/3};SDL_RenderDrawRect(renderer,&body);
        const SDL_Point tab[]={{x,y+size/4},{x,y+size/8},{x+size/2,y+size/8},{x+size*2/3,y+size/4}};SDL_RenderDrawLines(renderer,tab,4);
    }else{
        const int fold=std::max(2,size/3);
        const SDL_Point outline[]={{x,y},{x+size-fold,y},{x+size,y+fold},{x+size,y+size},{x,y+size},{x,y}};SDL_RenderDrawLines(renderer,outline,6);
        SDL_RenderDrawLine(renderer,x+size-fold,y,x+size-fold,y+fold);SDL_RenderDrawLine(renderer,x+size-fold,y+fold,x+size,y+fold);
        if(kind==FileRowIcon::Marked)drawActiveIndicator(renderer,{x,y+fold,size,size-fold},color);
        else SDL_RenderDrawLine(renderer,x+size/4,y+size*2/3,x+size*3/4,y+size*2/3);
    }
}
