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
#include <string>
#include <unistd.h>

namespace {
enum Check {None,QuickCapture,QuickSame,CreditsCapture,CreditsSame,Stopped,SecondCredits};
struct Step {SDL_Keycode key;Check check;};
const Step steps[]={
    {SDLK_F2,QuickCapture},{SDLK_F1,QuickSame},{SDLK_PAGEUP,QuickSame},{SDLK_F2,None},
    {SDLK_LEFT,None},{SDLK_UP,None},{SDLK_UP,None},{SDLK_RETURN,None},{SDLK_DOWN,None},{SDLK_RETURN,CreditsCapture},
    {SDLK_F1,CreditsSame},{SDLK_F2,CreditsSame},{SDLK_ESCAPE,Stopped},
    {SDLK_ESCAPE,None},{SDLK_DOWN,None},{SDLK_DOWN,None},{SDLK_RETURN,None},{SDLK_DOWN,None},{SDLK_DOWN,None},{SDLK_DOWN,None},
    {SDLK_RETURN,None},{SDLK_ESCAPE,None},{SDLK_UP,None},{SDLK_UP,None},{SDLK_RETURN,None},{SDLK_DOWN,None},{SDLK_RETURN,SecondCredits},
    {SDLK_ESCAPE,Stopped}
};
bool networkMode(){return std::getenv("RETRORUN_PROBE_NETWORK_SETTINGS")!=nullptr;}
const SDL_Keycode networkKeys[]={SDLK_LEFT,SDLK_RETURN,SDLK_UP,SDLK_UP,SDLK_UP,SDLK_UP,SDLK_F1,SDLK_F2,SDLK_RETURN,SDLK_RETURN,SDLK_DOWN,SDLK_RETURN,SDLK_ESCAPE,SDLK_RETURN,SDLK_ESCAPE,SDLK_ESCAPE};
int networkPending=-1;std::uint64_t settingsNetworkHash=0;
bool setupMode(){return std::getenv("RETRORUN_PROBE_ACHIEVEMENT_SETUP")!=nullptr;}
const SDL_Keycode setupKeys[]={SDLK_RIGHT,SDLK_RIGHT,SDLK_DOWN,SDLK_DOWN,SDLK_RETURN,SDLK_F1,SDLK_F2,SDLK_RETURN,SDLK_RETURN,SDLK_LEFT,SDLK_RETURN,SDLK_RETURN,0,SDLK_KP_ENTER,0,SDLK_KP_ENTER,SDLK_F12};
int setupPending=-1;
bool achievementMode(){return std::getenv("RETRORUN_PROBE_ACHIEVEMENTS")!=nullptr;}
const SDL_Keycode achievementKeys[]={SDLK_RIGHT,SDLK_RIGHT,SDLK_DOWN,SDLK_DOWN,SDLK_RETURN,SDLK_F1,SDLK_F2,SDLK_RETURN,SDLK_DOWN,SDLK_F1,SDLK_F2,SDLK_f,SDLK_ESCAPE,SDLK_ESCAPE};
bool accountMode(){return std::getenv("RETRORUN_PROBE_ACCOUNT")!=nullptr;}
const SDL_Keycode accountKeys[]={SDLK_LEFT,SDLK_RETURN,SDLK_DOWN,SDLK_DOWN,SDLK_DOWN,SDLK_DOWN,SDLK_DOWN,SDLK_DOWN,SDLK_RETURN,SDLK_F12,SDLK_RETURN,0,SDLK_KP_ENTER,0,SDLK_F3,SDLK_F3,SDLK_KP_ENTER,SDLK_F12,SDLK_F1,SDLK_F2,SDLK_ESCAPE};
bool slotMode(){return std::getenv("RETRORUN_PROBE_SLOTS")!=nullptr;}
const SDL_Keycode latestSlotSteps[]={SDLK_RETURN,SDLK_DOWN,SDLK_RETURN,SDLK_LEFT,SDLK_RETURN};
const SDL_Keycode freshSlotSteps[]={SDLK_RETURN,SDLK_RETURN};
const SDL_Keycode slotSteps[]={SDLK_RETURN,SDLK_F1,SDLK_F2,SDLK_RIGHT,SDLK_LEFT,SDLK_ESCAPE,SDLK_RETURN,SDLK_UP,SDLK_RETURN,SDLK_LEFT,SDLK_RETURN};
int slotPending=-1;
std::uint64_t slotHash=0;
bool searchMode(){return std::getenv("RETRORUN_PROBE_SEARCH")!=nullptr;}
bool tabMode(){return std::getenv("RETRORUN_PROBE_TABS")!=nullptr;}
const SDL_Keycode tabKeys[]={SDLK_RIGHT,SDLK_RIGHT,SDLK_RIGHT,SDLK_RIGHT,SDLK_LEFT,SDLK_LEFT,SDLK_LEFT,SDLK_LEFT};
bool tabPending=false,tabChanged=false;
unsigned tabFrames=0;Uint32 tabFirstFrame=0;
std::uint64_t tabContent=0,tabHeader=0,tabFooter=0;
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
struct SearchStep {int type;SDL_Keycode key;int slot;bool save;};
const SearchStep searchSteps[]={
    {SDL_KEYDOWN,SDLK_F12,0,true},{SDL_KEYDOWN,SDLK_y,1,true},
    {SDL_KEYDOWN,SDLK_F1,1,false},{SDL_KEYDOWN,SDLK_F2,1,false},
    {SDL_CONTROLLERBUTTONDOWN,SDL_CONTROLLER_BUTTON_A,2,true},
    {SDL_CONTROLLERBUTTONDOWN,SDL_CONTROLLER_BUTTON_X,1,false},
    {SDL_TEXTINPUT,0,3,true},{SDL_KEYDOWN,SDLK_KP_ENTER,-1,false},
    {SDL_KEYDOWN,SDLK_F12,4,true},{SDL_KEYDOWN,SDLK_y,5,true},
    {SDL_KEYDOWN,SDLK_F1,5,false},{SDL_KEYDOWN,SDLK_ESCAPE,4,false},
    {SDL_KEYDOWN,SDLK_ESCAPE,0,false}
};
int searchPending=-1;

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
    if(!event)return 0;
    if(std::getenv("RETRORUN_PROBE_QUIT")){SDL_zero(*event);event->type=SDL_QUIT;return 1;}
    if(tabMode() && tabPending)return 0;
    if(SDL_GetTicks()-previous<140)return 0;
    if((searchMode() || accountMode() || achievementMode() || setupMode() || networkMode()) && SDL_GetTicks()-previous<600)return 0;
    previous=SDL_GetTicks();SDL_zero(*event);
    if(tabMode()){
        if(step==std::size(tabKeys)){require(completed,"Missing tab animation check");event->type=SDL_QUIT;return 1;}
        tabPending=true;tabFrames=0;tabChanged=false;event->type=SDL_KEYDOWN;event->key.keysym.sym=tabKeys[step++];return 1;
    }
    if(networkMode()){
        if(step==std::size(networkKeys)){event->type=SDL_QUIT;return 1;}
        networkPending=step;event->type=SDL_KEYDOWN;event->key.keysym.sym=networkKeys[step++];return 1;
    }
    if(setupMode()){
        const bool cancel=std::getenv("RETRORUN_PROBE_SETUP_CANCEL")!=nullptr;
        if(step==(cancel?13:std::size(setupKeys))){event->type=SDL_QUIT;return 1;}
        setupPending=step;const auto key=cancel && step>=11?(step++==11?SDLK_ESCAPE:SDLK_F12):setupKeys[step++];
        if(key){event->type=SDL_KEYDOWN;event->key.keysym.sym=key;}
        else{event->type=SDL_TEXTINPUT;std::snprintf(event->text.text,sizeof(event->text.text),"%s",setupPending==12?"FixtureUser":"FixturePassword");}
        return 1;
    }
    if(achievementMode()){
        if(step==std::size(achievementKeys)){event->type=SDL_QUIT;return 1;}
        event->type=SDL_KEYDOWN;event->key.keysym.sym=achievementKeys[step++];return 1;
    }
    if(accountMode()){
        if(step==std::size(accountKeys)){event->type=SDL_QUIT;return 1;}
        const auto key=accountKeys[step];
        if(key==SDLK_F3){event->type=SDL_CONTROLLERBUTTONDOWN;event->cbutton.button=SDL_CONTROLLER_BUTTON_RIGHTSHOULDER;}
        else if(key){event->type=SDL_KEYDOWN;event->key.keysym.sym=key;}
        else{event->type=SDL_TEXTINPUT;std::snprintf(event->text.text,sizeof(event->text.text),"%s",step==11?"FixtureUser":"FixturePassword");}
        ++step;return 1;
    }
    if(slotMode()){
        if(access(std::getenv("RETRORUN_PROBE_SLOTS"),F_OK)==0){event->type=SDL_QUIT;return 1;}
        const bool fresh=std::getenv("RETRORUN_PROBE_SLOT_FRESH")!=nullptr;
        const bool latest=std::getenv("RETRORUN_PROBE_SLOT_LATEST")!=nullptr;
        require(step<(latest?std::size(latestSlotSteps):fresh?std::size(freshSlotSteps):std::size(slotSteps)),"State selection did not launch through the normal pipeline");
        slotPending=step;event->type=SDL_KEYDOWN;event->key.keysym.sym=latest?latestSlotSteps[step++]:fresh?freshSlotSteps[step++]:slotSteps[step++];return 1;
    }
    if(searchMode()){
        if(step==std::size(searchSteps)){require(completed,"Missing search modal check");event->type=SDL_QUIT;return 1;}
        const auto action=searchSteps[step];searchPending=static_cast<int>(step++);event->type=action.type;
        if(action.type==SDL_KEYDOWN)event->key.keysym.sym=action.key;
        else if(action.type==SDL_CONTROLLERBUTTONDOWN)event->cbutton.button=static_cast<Uint8>(action.key);
        else std::snprintf(event->text.text,sizeof(event->text.text),"puzzle");
        return 1;
    }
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
    if(networkMode()){
        if(networkPending<0)return;
        const int action=networkPending;networkPending=-1;
        if(action==5)settingsNetworkHash=title(renderer,true);
        if(action==6 || action==7 || action==12 || action==14)require(title(renderer,true)==settingsNetworkHash,"Network Back or modal shortcut lost the Settings context");
        return;
    }
    if(tabMode()){
        if(!tabPending)return;
        int width=0,height=0;SDL_GetRendererOutputSize(renderer,&width,&height);
        std::vector<Uint32> pixels(width*height);
        require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),width*4)==0,"Tab animation readback failed");
        const auto hash=[&](int top,int bottom){std::uint64_t value=14695981039346656037ull;for(int y=top;y<bottom;++y)for(int x=0;x<width;++x){value^=pixels[y*width+x];value*=1099511628211ull;}return value;};
        const auto content=hash(36,height-36),header=hash(0,36),footer=hash(height-36,height);
        if(!tabFrames){tabFirstFrame=SDL_GetTicks();tabContent=content;tabHeader=header;tabFooter=footer;}
        else{tabChanged|=content!=tabContent;require(header==tabHeader && footer==tabFooter,"Tab animation moved global tabs or footer");}
        ++tabFrames;
        if(SDL_GetTicks()-tabFirstFrame>=240){
            require(tabChanged && tabFrames>=3,"Tab contents did not animate");tabPending=false;
            if(step==std::size(tabKeys)){completed=true;std::puts("Application tab animation, wraparound and fixed shell passed");}
        }
        return;
    }
    if(setupMode()){
        if(setupPending==10 || setupPending==16 || (setupPending==12 && std::getenv("RETRORUN_PROBE_SETUP_CANCEL"))){
            int width=0,height=0;SDL_GetRendererOutputSize(renderer,&width,&height);std::vector<Uint32> pixels(width*36);
            SDL_Rect area{0,0,width,36};require(SDL_RenderReadPixels(renderer,&area,SDL_PIXELFORMAT_ARGB8888,pixels.data(),width*4)==0,"Setup tab readback failed");
            const int margin=std::max(12,width/32),cell=(width-2*margin)/4,section=setupPending==10?3:2;int red=0;
            for(int y=29;y<33;++y)for(int x=margin+cell*section;x<margin+cell*(section+1);++x){const auto c=pixels[y*width+x];red+=int((c>>16)&255)>int((c>>8)&255)+12;}
            require(red>20,"Configure did not navigate to Tools or login did not restore Activity");
        }
        return;
    }
    if(accountMode() || achievementMode())return;
    if(slotMode()){
        if(std::getenv("RETRORUN_PROBE_SLOT_FRESH") || std::getenv("RETRORUN_PROBE_SLOT_LATEST"))return;
        if(slotPending<0)return;
        int width=0,height=0;SDL_GetRendererOutputSize(renderer,&width,&height);
        std::vector<Uint32> pixels(width*(height-36));
        SDL_Rect area{0,0,width,height-36};require(SDL_RenderReadPixels(renderer,&area,SDL_PIXELFORMAT_ARGB8888,pixels.data(),width*4)==0,"Slot readback failed");
        std::uint64_t hash=14695981039346656037ull;for(auto pixel:pixels){hash^=pixel;hash*=1099511628211ull;}
        if(slotPending==0)slotHash=hash;
        if(slotPending==1 || slotPending==2 || slotPending==4 || slotPending==6)require(hash==slotHash,"Slot modal ownership or selection restoration failed");
        slotPending=-1;return;
    }
    if(searchMode()){
        if(searchPending<0)return;
        const auto action=searchSteps[searchPending];searchPending=-1;
        if(action.slot<0)return;
        int width=0,height=0;SDL_GetRendererOutputSize(renderer,&width,&height);
        SDL_Rect area{0,0,width,height-36};std::vector<Uint32> pixels(area.w*area.h);
        require(SDL_RenderReadPixels(renderer,&area,SDL_PIXELFORMAT_ARGB8888,pixels.data(),width*4)==0,"Search readback failed");
        std::uint64_t hash=14695981039346656037ull;for(auto pixel:pixels){hash^=pixel;hash*=1099511628211ull;}
        if(action.save)navHashes[action.slot]=hash;
        else if(navHashes[action.slot]!=hash){std::fprintf(stderr,"Search step %u slot %d mismatch\n",step,action.slot);_exit(92);}
        if(const char* directory=std::getenv("RETRORUN_PREVIEW_DIR"))if(action.save){
            auto* surface=SDL_CreateRGBSurfaceWithFormatFrom(pixels.data(),width,area.h,32,width*4,SDL_PIXELFORMAT_ARGB8888);
            const auto path=std::string(directory)+"/search-"+std::to_string(action.slot)+".bmp";
            SDL_SaveBMP(surface,path.c_str());SDL_FreeSurface(surface);
        }
        if(step==std::size(searchSteps)){
            require(navHashes[0]!=navHashes[1] && navHashes[1]!=navHashes[2] && navHashes[3]!=navHashes[4],"Search keyboard/results did not change");
            completed=true;std::puts("Application global search, controller text entry and modal ownership passed");
        }
        return;
    }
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
extern "C" SDL_Window* SDL_CreateWindow(const char* title,int x,int y,int width,int height,Uint32 flags){
    static const auto original=reinterpret_cast<SDL_Window*(*)(const char*,int,int,int,int,Uint32)>(dlsym(RTLD_NEXT,"SDL_CreateWindow"));
    return original(title,x,y,(tabMode() || networkMode())?640:width,(tabMode() || networkMode())?480:height,flags);
}
