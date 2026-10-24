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
                        const auto leaving=pixel(size.x/2,size.y/2);
                        require(((leaving>>16)&0xff)>18 && (leaving&0xff)<=22,"Incoming page leaked through outgoing page");
                        frame(started+140);
                        require(pixel(size.x/2,size.y/2)==0xff121216u,"Midpoint must show only theme background");
                        frame(started+220);
                        const auto entering=pixel(size.x/2,size.y/2);
                        require((entering&0xff)>100 && ((entering>>16)&0xff)<=18,"Previous page leaked through incoming page");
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

            // Cold, alpha-bearing cover and its case must be captured together;
            // the old red page must never show through their incoming pixels.
            SDL_Texture* cover=nullptr;
            ThemeColors transparentTheme;transparentTheme.background={18,18,22,0};
            transition.setThemeColors(transparentTheme);
            const SDL_Rect picture{size.x/4,size.y/4,size.x/2,size.y/2};
            for(const auto type:{SystemTransition::Slide,SystemTransition::Fade,SystemTransition::Rotate}){
                selected=0;
                transition.start(renderer,size.x,size.y,type,1,change,[&]{
                    if(!selected){SDL_SetRenderDrawColor(renderer,240,0,0,255);SDL_RenderClear(renderer);return;}
                    if(!cover){
                        SDL_Delay(35); // Simulate one cold decode/upload, not a per-frame load.
                        auto* image=SDL_CreateRGBSurfaceWithFormat(0,8,8,32,SDL_PIXELFORMAT_ARGB8888);
                        require(image!=nullptr,"Cover surface failed");
                        SDL_FillRect(image,nullptr,SDL_MapRGBA(image->format,0,0,240,200));
                        cover=SDL_CreateTextureFromSurface(renderer,image);SDL_FreeSurface(image);
                        require(cover!=nullptr,"Cover texture failed");SDL_SetTextureBlendMode(cover,SDL_BLENDMODE_BLEND);
                    }
                    SDL_RenderCopy(renderer,cover,nullptr,&picture);
                    SDL_SetRenderDrawColor(renderer,240,240,240,255);SDL_RenderDrawRect(renderer,&picture);
                });
                const auto ready=SDL_GetTicks();frame(ready);
                require(((pixel(size.x/2,size.y/2)>>16)&0xff)>220,"Cold cover loading consumed transition timing");
                frame(ready+260);const auto coverPixel=pixel(size.x/2,size.y/2);
                require((coverPixel&0xff)>150 && ((coverPixel>>16)&0xff)<=18,"Old tab visible inside incoming cover");
                transition.clear();
            }
            SDL_DestroyTexture(cover);

            // Snapshot preparation must not inherit or leak another component's
            // viewport, clipping, scale, blend or draw-color state.
            SDL_Rect viewport{4,6,size.x-8,size.y-12},clip{3,5,size.x/3,size.y/3};
            SDL_RenderSetScale(renderer,.75f,.75f);SDL_RenderSetViewport(renderer,&viewport);SDL_RenderSetClipRect(renderer,&clip);
            SDL_RenderGetViewport(renderer,&viewport);SDL_RenderGetClipRect(renderer,&clip);
            SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_ADD);SDL_SetRenderDrawColor(renderer,1,2,3,4);
            transition.start(renderer,size.x,size.y,SystemTransition::Fade,1,change,draw);
            SDL_Rect actual{};SDL_RenderGetViewport(renderer,&actual);
            require(SDL_RectEquals(&actual,&viewport),"Snapshot leaked viewport");SDL_RenderGetClipRect(renderer,&actual);
            require(SDL_RenderIsClipEnabled(renderer) && SDL_RectEquals(&actual,&clip),"Snapshot leaked clipping");
            float scaleX=0,scaleY=0;SDL_RenderGetScale(renderer,&scaleX,&scaleY);
            require(scaleX==.75f && scaleY==.75f,"Snapshot leaked scale");
            SDL_BlendMode mode;SDL_GetRenderDrawBlendMode(renderer,&mode);require(mode==SDL_BLENDMODE_ADD,"Snapshot leaked blend mode");
            Uint8 red=0,green=0,blue=0,alpha=0;SDL_GetRenderDrawColor(renderer,&red,&green,&blue,&alpha);
            require(red==1 && green==2 && blue==3 && alpha==4,"Snapshot leaked color");
            transition.clear();
            SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);
        }
        SDL_Quit();std::cout<<"Game-list transitions, directions, fade, resize and cleanup passed\n";
    } catch (const std::exception& error) {
        std::cerr<<error.what()<<'\n';return 1;
    }
}
