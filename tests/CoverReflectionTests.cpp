#include "ui/CoverReflection.h"
#include <vector>
#include <stdexcept>
#include <iostream>
#include <cstdlib>
void check(bool ok,const char* reason){if(!ok)throw std::runtime_error(reason);}
int main(){
    check(SDL_Init(0)==0,"SDL init");
    auto* surface=SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888);
    auto* renderer=SDL_CreateSoftwareRenderer(surface);check(renderer,"renderer");
    const SDL_Rect picture{350,95,160,230},clip{10,10,620,460};
    CoverReflection reflection(37);reflection.setEnabled(true);reflection.available(true);
    Uint32 now=0;unsigned starts=0,ends=0;bool previous=false;
    std::vector<Uint32> intervals;
    for(unsigned i=0;i<1000;++i){now+=100;reflection.update(now,true);if(reflection.moving() && !previous){++starts;intervals.push_back(now);}if(!reflection.moving() && previous)++ends;previous=reflection.moving();}
    check(starts>3 && ends>3,"No recurring glints");
    bool varied=false;for(unsigned i=2;i<intervals.size();++i)varied|=intervals[i]-intervals[i-1]!=intervals[1]-intervals[0];check(varied,"Glints repeat at fixed intervals");
    while(!reflection.moving()){now+=100;reflection.update(now,true);}for(int i=0;i<7;++i){now+=100;reflection.update(now,true);}
    SDL_SetRenderDrawColor(renderer,20,30,40,255);SDL_RenderClear(renderer);
    SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_NONE);SDL_RenderSetClipRect(renderer,&clip);
    std::vector<Uint32> before(640*480),after(640*480);SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,before.data(),640*4);
    reflection.draw(renderer,picture);SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,after.data(),640*4);
    bool changed=false;for(int y=0;y<480;++y)for(int x=0;x<640;++x){bool inside=x>=picture.x && x<picture.x+picture.w && y>=picture.y && y<picture.y+picture.h;if(inside)changed|=before[y*640+x]!=after[y*640+x];else check(before[y*640+x]==after[y*640+x],"Reflection escaped cover");}check(changed,"No visible reflection");
    SDL_Rect restored{};SDL_RenderGetClipRect(renderer,&restored);check(SDL_RectEquals(&clip,&restored),"Clip leaked");SDL_BlendMode mode;SDL_GetRenderDrawBlendMode(renderer,&mode);check(mode==SDL_BLENDMODE_NONE,"Blend leaked");Uint8 r,g,b,a;SDL_GetRenderDrawColor(renderer,&r,&g,&b,&a);check(r==20 && g==30 && b==40 && a==255,"Draw color leaked");
    reflection.update(now+60000,false);reflection.update(now+60100,true);check(reflection.moving(),"Hidden clock advanced");
    reflection.setEnabled(false);check(!reflection.moving() && !reflection.update(now+60200,true),"OFF still animates");
    SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);SDL_Quit();std::cout<<"Cover reflection clips, restores SDL state, varies timing and pauses hidden/OFF\n";
}
