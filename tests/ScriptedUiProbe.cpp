#include <SDL.h>
#include <dlfcn.h>
#include <fstream>
#include <vector>
#include <string>
#include <algorithm>
#include <cstdlib>
#include <cstdio>
#include <cerrno>
#include <atomic>
namespace {
SDL_Renderer* renderer=nullptr;std::vector<std::string> commands;std::size_t next=0;Uint32 previous=0,pauseUntil=0;unsigned interval=300;bool loaded=false;
Uint8 heldKeys[SDL_NUM_SCANCODES]{};
std::atomic<unsigned long long> textureCreates{0},surfaceUploads{0};
bool inject(SDL_Event* event){
    if(!event)return false;
    if(!loaded){loaded=true;const char* path=std::getenv("RETRORUN_UI_SCRIPT");if(path){std::ifstream input(path);std::string line;while(std::getline(input,line))if(!line.empty() && line.front()!='#')commands.push_back(line);}}
    if(!renderer || SDL_GetTicks()-previous<interval || !SDL_TICKS_PASSED(SDL_GetTicks(),pauseUntil))return false;
    previous=SDL_GetTicks();SDL_zero(*event);
    if(next>=commands.size()){event->type=SDL_QUIT;return true;}
    const auto command=commands[next++];
    if(command.rfind("SCREEN ",0)==0){
        if(const char* last=std::getenv("RETRORUN_UI_BEFORE_PRESENT")){if(auto* image=SDL_LoadBMP(last)){SDL_SaveBMP(image,command.substr(7).c_str());SDL_FreeSurface(image);event->type=SDL_USEREVENT;return true;}}
        int w,h;SDL_GetRendererOutputSize(renderer,&w,&h);auto* image=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_ARGB8888);
        if(!image || SDL_RenderReadPixels(renderer,nullptr,image->format->format,image->pixels,image->pitch) || SDL_SaveBMP(image,command.substr(7).c_str())){std::fprintf(stderr,"Screenshot failed\n");std::abort();}
        SDL_FreeSurface(image);event->type=SDL_USEREVENT;return true;
    }
    if(command.rfind("RATE ",0)==0){interval=std::clamp(std::atoi(command.c_str()+5),1,1000);event->type=SDL_USEREVENT;return true;}
    if(command.rfind("PAUSE ",0)==0){pauseUntil=SDL_GetTicks()+std::clamp(std::atoi(command.c_str()+6),0,10000);event->type=SDL_USEREVENT;return true;}
    if(command=="FOCUS_LOST" || command=="FOCUS_GAINED"){
        event->type=SDL_WINDOWEVENT;event->window.event=command=="FOCUS_LOST"?SDL_WINDOWEVENT_FOCUS_LOST:SDL_WINDOWEVENT_FOCUS_GAINED;return true;
    }
    if(command.rfind("THEME ",0)==0){std::ofstream out(command.substr(6));const auto* theme=std::getenv("RETRORUN_OSD_THEME");out<<(theme?theme:"");event->type=SDL_USEREVENT;return true;}
    if(command.rfind("COUNTERS ",0)==0){std::ofstream out(command.substr(9));out<<textureCreates.load()<<" "<<surfaceUploads.load()<<"\n";event->type=SDL_USEREVENT;return true;}
    if(command=="WAIT"){event->type=SDL_USEREVENT;return true;}
    if(command.rfind("HOLD ",0)==0 || command.rfind("RELEASE ",0)==0){
        const bool down=command.rfind("HOLD ",0)==0;
        const auto key=SDL_GetKeyFromName(command.substr(down?5:8).c_str());
        heldKeys[SDL_GetScancodeFromKey(key)]=down;
        event->type=down?SDL_KEYDOWN:SDL_KEYUP;event->key.keysym.sym=key;return true;
    }
    if(command.rfind("PAD ",0)==0 || command.rfind("PAD_UP ",0)==0){
        const bool down=command.rfind("PAD ",0)==0;
        event->type=down?SDL_CONTROLLERBUTTONDOWN:SDL_CONTROLLERBUTTONUP;
        event->cbutton.button=SDL_GameControllerGetButtonFromString(command.substr(down?4:7).c_str());return true;
    }
    if(command.rfind("TEXT ",0)==0){event->type=SDL_TEXTINPUT;SDL_strlcpy(event->text.text,command.substr(5).c_str(),sizeof(event->text.text));return true;}
    event->type=SDL_KEYDOWN;
    if(command=="ACCEPT")event->key.keysym.sym=SDLK_KP_ENTER;
    else event->key.keysym.sym=SDL_GetKeyFromName(command.c_str());
    return true;
}
}
extern "C" int SDL_PollEvent(SDL_Event* event){static auto original=reinterpret_cast<int(*)(SDL_Event*)>(dlsym(RTLD_NEXT,"SDL_PollEvent"));if(inject(event))return 1;return original(event);}
extern "C" int SDL_WaitEventTimeout(SDL_Event* event,int timeout){static auto original=reinterpret_cast<int(*)(SDL_Event*,int)>(dlsym(RTLD_NEXT,"SDL_WaitEventTimeout"));if(inject(event))return 1;return original(event,std::min(timeout,20));}
extern "C" void SDL_RenderPresent(SDL_Renderer* value){static auto original=reinterpret_cast<void(*)(SDL_Renderer*)>(dlsym(RTLD_NEXT,"SDL_RenderPresent"));renderer=value;
if(const char* capture=std::getenv("RETRORUN_UI_BEFORE_PRESENT")){int w,h;SDL_GetRendererOutputSize(value,&w,&h);auto* frame=SDL_CreateRGBSurfaceWithFormat(0,w,h,32,SDL_PIXELFORMAT_ARGB8888);if(frame){if(!SDL_RenderReadPixels(value,nullptr,frame->format->format,frame->pixels,frame->pitch))SDL_SaveBMP(frame,capture);SDL_FreeSurface(frame);}}
original(value);}
extern "C" SDL_Window* SDL_CreateWindow(const char* title,int x,int y,int,int,Uint32 flags){static auto original=reinterpret_cast<SDL_Window*(*)(const char*,int,int,int,int,Uint32)>(dlsym(RTLD_NEXT,"SDL_CreateWindow"));const auto width=std::getenv("RETRORUN_UI_WIDTH"),height=std::getenv("RETRORUN_UI_HEIGHT");return original(title,x,y,width?std::clamp(std::atoi(width),240,3840):640,height?std::clamp(std::atoi(height),240,2160):480,flags);}

// Integration tests must never execute real device power commands.
extern "C" int execv(const char* path,char* const argv[]){
    static auto original=reinterpret_cast<int(*)(const char*,char* const[])>(dlsym(RTLD_NEXT,"execv"));
    if(const char* marker=std::getenv("RETRORUN_FORBID_SYSTEM_ACTIONS")){
        const std::string executable=path?path:"";
        if(executable=="/usr/bin/systemctl"){
            std::ofstream(marker,std::ios::app)<<"Forbidden system action\n";
            errno=EPERM;return -1;
        }
    }
    return original(path,argv);
}

extern "C" const Uint8* SDL_GetKeyboardState(int* count){
    static auto original=reinterpret_cast<const Uint8*(*)(int*)>(dlsym(RTLD_NEXT,"SDL_GetKeyboardState"));
    const auto* real=original(count);static Uint8 combined[SDL_NUM_SCANCODES];
    for(int i=0;i<SDL_NUM_SCANCODES;++i)combined[i]=real[i] || heldKeys[i];
    return combined;
}

extern "C" SDL_Texture* SDL_CreateTexture(SDL_Renderer* r,Uint32 format,int access,int w,int h){
    static auto original=reinterpret_cast<SDL_Texture*(*)(SDL_Renderer*,Uint32,int,int,int)>(dlsym(RTLD_NEXT,"SDL_CreateTexture"));
    ++textureCreates;return original(r,format,access,w,h);
}
extern "C" SDL_Texture* SDL_CreateTextureFromSurface(SDL_Renderer* r,SDL_Surface* s){
    static auto original=reinterpret_cast<SDL_Texture*(*)(SDL_Renderer*,SDL_Surface*)>(dlsym(RTLD_NEXT,"SDL_CreateTextureFromSurface"));
    ++surfaceUploads;return original(r,s);
}
