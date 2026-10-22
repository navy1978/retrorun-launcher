// Linux test-only SDL event injector. Exercises the real executable with dummy
// video/audio; never installed, loaded on the console or used with user data.
#include <SDL.h>
#include <dlfcn.h>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <vector>
#include <algorithm>
#include <array>
#include <unistd.h>

namespace {
enum Check {None,QuickCapture,QuickSame,CreditsCapture,CreditsSame,Stopped,SecondCredits};
struct Step {SDL_Keycode key;Check check;};
const Step steps[]={
    {SDLK_F2,QuickCapture},{SDLK_F1,QuickSame},{SDLK_PAGEUP,QuickSame},{SDLK_F2,None},
    {SDLK_LEFT,None},{SDLK_DOWN,None},{SDLK_RETURN,None},{SDLK_DOWN,None},{SDLK_RETURN,CreditsCapture},
    {SDLK_F1,CreditsSame},{SDLK_F2,CreditsSame},{SDLK_ESCAPE,Stopped},
    {SDLK_UP,None},{SDLK_RETURN,None},{SDLK_DOWN,None},{SDLK_DOWN,None},{SDLK_DOWN,None},
    {SDLK_RETURN,None},{SDLK_ESCAPE,None},{SDLK_DOWN,None},{SDLK_RETURN,None},{SDLK_DOWN,None},{SDLK_RETURN,SecondCredits},
    {SDLK_ESCAPE,Stopped}
};
bool navigationMode(){return std::getenv("RETRORUN_PROBE_NAVIGATION")!=nullptr;}
struct NavStep { SDL_Keycode key; int slot; bool save; };
// Each slot compares real rendered content after leaving/reentering a section.
const NavStep navSteps[]={
    {SDLK_F12,0,true},{SDLK_DOWN,1,true},{SDLK_RETURN,2,true},
    {SDLK_PAGEDOWN,3,true},{SDLK_PAGEUP,2,false},{SDLK_PAGEUP,2,false},{SDLK_PAGEDOWN,3,false},
    {SDLK_RIGHT,4,true},{SDLK_PAGEDOWN,4,false},{SDLK_LEFT,0,false},
    {SDLK_RETURN,5,true},{SDLK_PAGEDOWN,6,true},{SDLK_ESCAPE,0,false},
    {SDLK_DOWN,1,false},{SDLK_RETURN,2,false},{SDLK_RIGHT,4,false},
    {SDLK_RIGHT,7,true},{SDLK_DOWN,8,true},{SDLK_LEFT,4,false},{SDLK_RIGHT,7,false},
    {SDLK_RIGHT,9,true},{SDLK_DOWN,10,true},{SDLK_LEFT,7,false},{SDLK_RIGHT,9,false},
    {SDLK_F2,11,true},{SDLK_RIGHT,11,false},{SDLK_PAGEDOWN,11,false},{SDLK_F1,11,false},
    {SDLK_F2,9,false}
};
std::array<std::uint64_t,12> navHashes{};int navPending=-1;
unsigned step=0;Check pending=None;Uint32 previous=0;
std::uint64_t quick=0,credits=0;
bool second=false,completed=false;
void require(bool value,const char* message){if(!value){std::fprintf(stderr,"Application probe: %s\n",message);_exit(90);}}
bool moduleLoaded(){void* library=dlopen("libxmp-lite.so.4",RTLD_LAZY|RTLD_NOLOAD);if(!library)return false;dlclose(library);return true;}
bool enabled(){const char* value=std::getenv("RETRORUN_PROBE_AUDIO");return value && value[0]=='1';}
std::uint64_t title(SDL_Renderer* renderer,bool info){
    int width=0,height=0;SDL_GetRendererOutputSize(renderer,&width,&height);
    const SDL_Rect region{width/4,(info?height/5:height/7)-14,width/2,28};
    std::vector<Uint32> pixels(region.w*region.h);
    require(SDL_RenderReadPixels(renderer,&region,SDL_PIXELFORMAT_ARGB8888,pixels.data(),region.w*4)==0,"Title readback failed");
    std::uint64_t hash=14695981039346656037ull;for(const auto pixel:pixels){hash^=pixel;hash*=1099511628211ull;}return hash;
}
int inject(SDL_Event* event){
    if(!event || SDL_GetTicks()-previous<140)return 0;
    previous=SDL_GetTicks();SDL_zero(*event);
    if(navigationMode()) {
        if(step==std::size(navSteps)){require(completed,"Missing final navigation check");event->type=SDL_QUIT;return 1;}
        navPending=static_cast<int>(step);event->type=SDL_KEYDOWN;
        event->key.keysym.sym=navSteps[step++].key;return 1;
    }
    if(step==sizeof(steps)/sizeof(steps[0])){require(completed,"Missing final audio/overlay check");event->type=SDL_QUIT;return 1;}
    const auto action=steps[step++];pending=action.check;
    event->type=SDL_KEYDOWN;event->key.keysym.sym=action.key;event->key.repeat=0;return 1;
}
}
extern "C" int SDL_PollEvent(SDL_Event* event){
    static const auto original=reinterpret_cast<int(*)(SDL_Event*)>(dlsym(RTLD_NEXT,"SDL_PollEvent"));
    const int result=original(event);return result?result:inject(event);
}
extern "C" int SDL_WaitEventTimeout(SDL_Event* event,int timeout){
    static const auto original=reinterpret_cast<int(*)(SDL_Event*,int)>(dlsym(RTLD_NEXT,"SDL_WaitEventTimeout"));
    if(inject(event))return 1;
    return original(event,std::min(timeout,20));
}
extern "C" void SDL_RenderPresent(SDL_Renderer* renderer){
    static const auto original=reinterpret_cast<void(*)(SDL_Renderer*)>(dlsym(RTLD_NEXT,"SDL_RenderPresent"));
    original(renderer);
    if(navigationMode()) {
        if(navPending<0)return;
        const auto action=navSteps[navPending];navPending=-1;
        int width=0,height=0;SDL_GetRendererOutputSize(renderer,&width,&height);
        SDL_Rect area{0,0,width,height-36};std::vector<Uint32> pixels(area.w*area.h);
        require(SDL_RenderReadPixels(renderer,&area,SDL_PIXELFORMAT_ARGB8888,pixels.data(),width*4)==0,"Navigation readback failed");
        std::uint64_t hash=14695981039346656037ull;for(auto pixel:pixels){hash^=pixel;hash*=1099511628211ull;}
        if(action.save)navHashes[action.slot]=hash;
        else if(navHashes[action.slot]!=hash){std::fprintf(stderr,"Navigation step %u, slot %d mismatch\n",step,action.slot);_exit(91);}
        if(step==std::size(navSteps)) {
            require(navHashes[0]!=navHashes[1] && navHashes[2]!=navHashes[3] && navHashes[5]!=navHashes[6],"Rows/pages did not move");
            require(navHashes[7]!=navHashes[8] && navHashes[9]!=navHashes[10],"Activity/Tools did not move");
            completed=true;std::puts("Application tab reset, hierarchy, paging and modal navigation passed");
        }
        return;
    }
    const auto check=pending;pending=None;
    if(check==QuickCapture)quick=title(renderer,true);
    else if(check==QuickSame)require(title(renderer,true)==quick,"A different shortcut escaped the Quick Info context");
    else if(check==CreditsCapture){credits=title(renderer,false);require(moduleLoaded()==enabled(),"Credits ignored initial UI Audio preference");}
    else if(check==CreditsSame){require(title(renderer,false)==credits,"START/SELECT escaped Credits");require(moduleLoaded()==enabled(),"Credits audio ownership changed after ignored shortcut");}
    else if(check==SecondCredits){second=true;require(moduleLoaded()!=enabled(),"Credits ignored the UI Audio toggle");}
    else if(check==Stopped){require(!moduleLoaded(),"Credits exit left music loaded");if(second){completed=true;std::puts("Application UI Audio and modal focus probe passed");}}
}
