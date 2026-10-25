// Explicit hardware probe, never run by the launcher. Uses a generated local
// test video; verifies retaining SDL window/renderer/texture across DRM handoff.
#include <SDL.h>
#include <SDL_syswm.h>
#include <sys/ioctl.h>
#include <sys/wait.h>
#include <unistd.h>
#include <iostream>
int main(int argc,char** argv){
 if(argc!=3)return 2;if(SDL_Init(SDL_INIT_VIDEO|SDL_INIT_GAMECONTROLLER))return 3;
 auto* window=SDL_CreateWindow("RetroRun media handoff probe",0,0,640,480,SDL_WINDOW_FULLSCREEN);
 auto* renderer=window?SDL_CreateRenderer(window,-1,SDL_RENDERER_ACCELERATED|SDL_RENDERER_PRESENTVSYNC):nullptr;if(!renderer){std::cerr<<SDL_GetError()<<'\n';return 4;}
 auto* texture=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,16,16);Uint32 pixels[256];for(int i=0;i<256;++i)pixels[i]=0xffd8ae58;SDL_UpdateTexture(texture,nullptr,pixels,16*4);
 auto draw=[&]{SDL_SetRenderDrawColor(renderer,15,15,15,255);SDL_RenderClear(renderer);SDL_Rect r{160,120,320,240};if(SDL_RenderCopy(renderer,texture,nullptr,&r))return false;SDL_RenderPresent(renderer);return true;};
 if(!draw())return 5;SDL_Delay(100);SDL_SysWMinfo info{};SDL_VERSION(&info.version);if(!SDL_GetWindowWMInfo(window,&info) || info.subsystem!=SDL_SYSWM_KMSDRM)return 6;
 const int drm=info.info.kmsdrm.drm_fd;SDL_RenderFlush(renderer);if(ioctl(drm,_IO('d',0x1f),0))return 7;
 const pid_t child=fork();if(!child){execl(argv[1],argv[1],"--no-config","--terminal=no","--vo=drm","--ao=null","--",argv[2],nullptr);_exit(127);}int status=0;if(child<0)return 8;
 while(waitpid(child,&status,WNOHANG)==0){SDL_Event event;while(SDL_PollEvent(&event)){}SDL_Delay(40);}
 if(ioctl(drm,_IO('d',0x1e),0))return 9;
 for(int i=0;i<20;++i){if(!draw())return 10;SDL_Delay(16);}const auto same=texture!=nullptr;
 SDL_DestroyTexture(texture);SDL_DestroyRenderer(renderer);SDL_DestroyWindow(window);SDL_Quit();
 std::cout<<"retained_sdl_resources="<<same<<" child_exit="<<(WIFEXITED(status)?WEXITSTATUS(status):-1)<<'\n';return WIFEXITED(status)&&WEXITSTATUS(status)==0?0:11;
}
