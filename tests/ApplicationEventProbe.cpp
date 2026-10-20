// Linux test-only SDL event injector. Exercises the real executable with dummy
// video/audio; never installed, loaded on the console or used with user data.
#include <SDL.h>
#include <dlfcn.h>
#include <cstdio>
#include <cstdlib>
#include <cstdint>
#include <vector>
#include <algorithm>
#include <unistd.h>

namespace {
enum Check {None,QuickCapture,QuickSame,CreditsCapture,CreditsSame,Stopped,SecondCredits};
struct Step {SDL_Keycode key;Check check;};
const Step steps[]={
    {SDLK_F2,QuickCapture},{SDLK_F1,QuickSame},{SDLK_PAGEUP,QuickSame},{SDLK_F2,None},
    {SDLK_PAGEUP,None},{SDLK_DOWN,None},{SDLK_RETURN,None},{SDLK_DOWN,None},{SDLK_RETURN,CreditsCapture},
    {SDLK_F1,CreditsSame},{SDLK_F2,CreditsSame},{SDLK_ESCAPE,Stopped},
    {SDLK_UP,None},{SDLK_RETURN,None},{SDLK_DOWN,None},{SDLK_DOWN,None},{SDLK_DOWN,None},
    {SDLK_RETURN,None},{SDLK_ESCAPE,None},{SDLK_DOWN,None},{SDLK_RETURN,None},{SDLK_DOWN,None},{SDLK_RETURN,SecondCredits},
    {SDLK_ESCAPE,Stopped}
};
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
    const auto check=pending;pending=None;
    if(check==QuickCapture)quick=title(renderer,true);
    else if(check==QuickSame)require(title(renderer,true)==quick,"A different shortcut escaped the Quick Info context");
    else if(check==CreditsCapture){credits=title(renderer,false);require(moduleLoaded()==enabled(),"Credits ignored initial UI Audio preference");}
    else if(check==CreditsSame){require(title(renderer,false)==credits,"START/SELECT escaped Credits");require(moduleLoaded()==enabled(),"Credits audio ownership changed after ignored shortcut");}
    else if(check==SecondCredits){second=true;require(moduleLoaded()!=enabled(),"Credits ignored the UI Audio toggle");}
    else if(check==Stopped){require(!moduleLoaded(),"Credits exit left music loaded");if(second){completed=true;std::puts("Application UI Audio and modal focus probe passed");}}
}
