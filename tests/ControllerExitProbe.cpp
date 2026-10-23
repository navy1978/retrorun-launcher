// Linux-only regression: hold an simulated SDL controller button while no
// further user events arrive. Never installed on the target device.
#include <SDL.h>
#include <dlfcn.h>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <vector>
#include <string>
#include <iterator>
#include <algorithm>
#include <unistd.h>
namespace {
int controllerToken=0;
SDL_GameController* controller=reinterpret_cast<SDL_GameController*>(&controllerToken);
unsigned step=0;Uint32 lastKey=0,entered=0,parentShown=0;bool held=false;
std::uint64_t parentTitle=0;
const SDL_Keycode keys[]={SDLK_LEFT,SDLK_DOWN,SDLK_DOWN,SDLK_DOWN,SDLK_DOWN,SDLK_DOWN,SDLK_DOWN,SDLK_RETURN,SDLK_RETURN,SDLK_LEFT,SDLK_RETURN};
void require(bool yes,const char* message){if(!yes){std::fprintf(stderr,"Controller exit probe: %s\n",message);_exit(95);}}
std::uint64_t title(SDL_Renderer* renderer){
    int w=0,h=0;SDL_GetRendererOutputSize(renderer,&w,&h);SDL_Rect area{w/4,h/5-15,w/2,30};
    std::vector<Uint32> pixels(area.w*area.h);require(SDL_RenderReadPixels(renderer,&area,SDL_PIXELFORMAT_ARGB8888,pixels.data(),area.w*4)==0,"Readback failed");
    std::uint64_t hash=14695981039346656037ull;for(auto p:pixels){hash^=p;hash*=1099511628211ull;}return hash;
}
int inject(SDL_Event* event){
    if(!event)return 0;const Uint32 now=SDL_GetTicks();
    if(step<std::size(keys)){
        if(now-lastKey<180)return 0;
        SDL_zero(*event);event->type=SDL_KEYDOWN;event->key.keysym.sym=keys[step++];lastKey=now;return 1;
    }
    if(!entered)return 0;
    if(!held && !parentShown && now-entered>=150){held=true;}
    require(parentShown || now-entered<2200,"Holding B changed state without presenting the parent menu");
    if(parentShown && held && now-parentShown>=200){held=false;}
    if(parentShown && now-parentShown>=500){SDL_zero(*event);event->type=SDL_QUIT;std::puts("Controller B hold presents Diagnostics without another input event");return 1;}
    return 0;
}
}
extern "C" int SDL_NumJoysticks(){return 1;}
extern "C" SDL_bool SDL_IsGameController(int index){return index==0?SDL_TRUE:SDL_FALSE;}
extern "C" SDL_GameController* SDL_GameControllerOpen(int){return controller;}
extern "C" void SDL_GameControllerClose(SDL_GameController*){}
extern "C" Uint8 SDL_GameControllerGetButton(SDL_GameController*,SDL_GameControllerButton button){return button==SDL_CONTROLLER_BUTTON_B && held?1:0;}
extern "C" Sint16 SDL_GameControllerGetAxis(SDL_GameController*,SDL_GameControllerAxis){return 0;}
extern "C" int SDL_GameControllerRumble(SDL_GameController*,Uint16,Uint16,Uint32){return -1;}
extern "C" int SDL_PollEvent(SDL_Event* event){static const auto original=reinterpret_cast<int(*)(SDL_Event*)>(dlsym(RTLD_NEXT,"SDL_PollEvent"));const int result=original(event);return result?result:inject(event);}
extern "C" int SDL_WaitEventTimeout(SDL_Event* event,int timeout){static const auto original=reinterpret_cast<int(*)(SDL_Event*,int)>(dlsym(RTLD_NEXT,"SDL_WaitEventTimeout"));if(inject(event))return 1;return original(event,std::min(timeout,20));}
extern "C" void SDL_RenderPresent(SDL_Renderer* renderer){
    static const auto original=reinterpret_cast<void(*)(SDL_Renderer*)>(dlsym(RTLD_NEXT,"SDL_RenderPresent"));original(renderer);
    if(step==8 && !parentTitle)parentTitle=title(renderer);
    if(step==std::size(keys)){
        if(!entered){entered=SDL_GetTicks();require(parentTitle && title(renderer)!=parentTitle,"Controller test did not open");}
        else if(title(renderer)==parentTitle){require(SDL_GetTicks()-entered>=1000,"B exited before hold threshold");if(!parentShown)parentShown=SDL_GetTicks();}
    }
}
extern "C" SDL_Window* SDL_CreateWindow(const char* title,int x,int y,int,int,Uint32 flags){
    static const auto original=reinterpret_cast<SDL_Window*(*)(const char*,int,int,int,int,Uint32)>(dlsym(RTLD_NEXT,"SDL_CreateWindow"));
    return original(title,x,y,640,480,flags);
}
