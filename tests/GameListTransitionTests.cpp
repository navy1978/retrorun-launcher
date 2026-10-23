#include "ui/GameListTransition.h"
#include <iostream>
#include <stdexcept>
#include <vector>

static void require(bool value,const char* message) {
    if (!value) throw std::runtime_error(message);
}
int main() {
    try {
        SDL_setenv("SDL_VIDEODRIVER","dummy",1);
        require(SDL_Init(SDL_INIT_VIDEO)==0,"SDL init failed");
        for (const auto size:{SDL_Point{320,240},SDL_Point{640,480},SDL_Point{1280,720}}) {
            auto* surface=SDL_CreateRGBSurfaceWithFormat(0,size.x,size.y,32,SDL_PIXELFORMAT_ARGB8888);
            require(surface!=nullptr,"Surface failed");
            auto* renderer=SDL_CreateSoftwareRenderer(surface);
            require(renderer && SDL_RenderTargetSupported(renderer),"Target renderer failed");
            GameListTransition transition;
            int selected=0,changes=0,draws=0;
            const auto draw=[&] {
                ++draws;
                SDL_SetRenderDrawColor(renderer,selected?0:240,0,selected?240:0,255);
                SDL_RenderClear(renderer);
            };
            const auto change=[&]{selected=1;++changes;};
            const auto pixel=[&](int x,int y) {
                Uint32 value=0;SDL_Rect at{x,y,1,1};
                require(SDL_RenderReadPixels(renderer,&at,SDL_PIXELFORMAT_ARGB8888,&value,4)==0,"Read failed");
                return value;
            };
            const auto frame=[&](Uint32 now) {
                SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);
                require(transition.render(renderer,size.x,size.y,now),"Missing transition frame");
            };
            transition.start(renderer,size.x,size.y,SystemTransition::None,1,change,draw);
            require(changes==1 && draws==0 && !transition.active(),"None must navigate without captures");
            for (const auto type:{SystemTransition::Slide,SystemTransition::Fade,SystemTransition::Rotate}) {
                for (int direction:{-1,1}) {
                    selected=0;changes=draws=0;
                    transition.start(renderer,size.x,size.y,type,direction,change,draw);
                    const Uint32 started=SDL_GetTicks();
                    require(changes==1 && draws==2 && transition.active(),"Capture/navigation count incorrect");
                    require(SDL_GetRenderTarget(renderer)==nullptr,"Capture leaked render target");
                    frame(started);
                    require(((pixel(size.x/2,size.y/2)>>16)&0xff)>200,"Initial page missing");
                    frame(started+60);
                    require(pixel(size.x/2,size.y-ControlHints::height+2)==0xff121216u,"Transition covered footer");
                    if (type==SystemTransition::Slide) {
                        const int incomingX=direction>0?size.x/10:size.x*9/10;
                        const int outgoingX=direction>0?size.x*9/10:size.x/10;
                        require((pixel(incomingX,size.y/2)&0xffffffu)==0x0000f0u,"Incoming page moved in wrong direction");
                        require((pixel(outgoingX,size.y/2)&0xffffffu)==0xf00000u,"Outgoing page moved in wrong direction");
                    } else {
                        const auto blended=pixel(size.x/2,size.y/2);
                        require((blended&0xff)>0 && ((blended>>16)&0xff)>0,"Fade did not blend both pages");
                    }
                    require(!transition.update(started+100),"Transition ended early");
                    require(transition.update(started+280) && !transition.active(),"Snapshots not released at end");
                }
            }
            transition.start(renderer,size.x,size.y,SystemTransition::Fade,1,change,draw);
            require(!transition.render(renderer,size.x+1,size.y,SDL_GetTicks()) && !transition.active(),"Resize must cancel stale snapshots");
            selected=0;changes=draws=0;
            transition.start(renderer,size.x,size.y,SystemTransition::Rotate,1,change,draw,36);
            const Uint32 tabStarted=SDL_GetTicks();frame(tabStarted+80);
            require(pixel(size.x/2,18)==0xff121216u,"Tab transition must leave global navigation untouched");
            require(pixel(size.x/2,size.y-ControlHints::height+2)==0xff121216u,"Tab transition must leave footer untouched");
            selected=0;changes=draws=0;
            transition.start(renderer,size.x,size.y,SystemTransition::Slide,-1,change,draw,36);
            require(changes==1 && draws==2 && transition.active(),"Rapid tab changes must navigate exactly once and replace snapshots");
            transition.clear();transition.clear();
            SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);
        }
        SDL_Quit();std::cout<<"Game-list transitions, directions, fade, resize and cleanup passed\n";
    } catch (const std::exception& error) {
        std::cerr<<error.what()<<'\n';return 1;
    }
}
