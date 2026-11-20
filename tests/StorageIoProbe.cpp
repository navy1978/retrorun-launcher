// Test-only I/O mapping. Production code has no fixture environment switches.
#include <SDL.h>
#include <SDL_ttf.h>
#include <dlfcn.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace {
const char* mapped(const char* path){
    if(!path)return path;
    if(std::strstr(path,"/retrorun-system-service"))if(const auto* fixture=std::getenv("RR_TEST_STORAGE_SERVICE"))return fixture;
    if(!std::strcmp(path,"/usr/lib/retrorun-os/retrorun-sd2"))if(const auto* fixture=std::getenv("RR_TEST_SD2_HELPER"))return fixture;
    if(!std::strcmp(path,"/usr/share/retrorun-os/storage-roots"))if(const auto* fixture=std::getenv("RR_TEST_STORAGE_ROOTS"))return fixture;
    if(!std::strcmp(path,"/proc/mounts"))if(const auto* fixture=std::getenv("RR_TEST_STORAGE_MOUNTS"))return fixture;
    return path;
}
void record(const char* text){if(const auto* path=std::getenv("RR_TEST_STORAGE_TEXT")){using Open=FILE*(*)(const char*,const char*);static auto open=reinterpret_cast<Open>(dlsym(RTLD_NEXT,"fopen"));if(auto* output=open(path,"a")){std::fprintf(output,"%s\n",text?text:"");std::fclose(output);}}}
}
extern "C" FILE* fopen(const char* path,const char* mode){using Fn=FILE*(*)(const char*,const char*);static auto original=reinterpret_cast<Fn>(dlsym(RTLD_NEXT,"fopen"));return original(mapped(path),mode);}
extern "C" FILE* fopen64(const char* path,const char* mode){using Fn=FILE*(*)(const char*,const char*);static auto original=reinterpret_cast<Fn>(dlsym(RTLD_NEXT,"fopen64"));return original(mapped(path),mode);}
extern "C" SDL_Surface* TTF_RenderUTF8_Blended(TTF_Font* font,const char* text,SDL_Color color){using Fn=SDL_Surface*(*)(TTF_Font*,const char*,SDL_Color);static auto original=reinterpret_cast<Fn>(dlsym(RTLD_NEXT,"TTF_RenderUTF8_Blended"));record(text);return original(font,text,color);}
extern "C" SDL_Surface* TTF_RenderUTF8_Blended_Wrapped(TTF_Font* font,const char* text,SDL_Color color,Uint32 width){using Fn=SDL_Surface*(*)(TTF_Font*,const char*,SDL_Color,Uint32);static auto original=reinterpret_cast<Fn>(dlsym(RTLD_NEXT,"TTF_RenderUTF8_Blended_Wrapped"));record(text);return original(font,text,color,width);}
#ifdef __linux__
#include <sys/stat.h>
extern "C" int __xstat(int version,const char* path,struct stat* info){using Fn=int(*)(int,const char*,struct stat*);static auto original=reinterpret_cast<Fn>(dlsym(RTLD_NEXT,"__xstat"));return original(version,mapped(path),info);}
extern "C" int __xstat64(int version,const char* path,struct stat64* info){using Fn=int(*)(int,const char*,struct stat64*);static auto original=reinterpret_cast<Fn>(dlsym(RTLD_NEXT,"__xstat64"));return original(version,mapped(path),info);}
extern "C" int stat(const char* path,struct stat* info){using Fn=int(*)(const char*,struct stat*);static auto original=reinterpret_cast<Fn>(dlsym(RTLD_NEXT,"stat"));return original(mapped(path),info);}
extern "C" int stat64(const char* path,struct stat64* info){using Fn=int(*)(const char*,struct stat64*);static auto original=reinterpret_cast<Fn>(dlsym(RTLD_NEXT,"stat64"));return original(mapped(path),info);}
#endif

extern "C" int access(const char* path,int mode){using Fn=int(*)(const char*,int);static auto original=reinterpret_cast<Fn>(dlsym(RTLD_NEXT,"access"));return original(mapped(path),mode);}
extern "C" int execv(const char* path,char* const argv[]){using Fn=int(*)(const char*,char* const[]);static auto original=reinterpret_cast<Fn>(dlsym(RTLD_NEXT,"execv"));return original(mapped(path),argv);}
extern "C" SDL_Window* SDL_CreateWindow(const char* title,int x,int y,int width,int height,Uint32 flags){
    using Fn=SDL_Window*(*)(const char*,int,int,int,int,Uint32);static auto original=reinterpret_cast<Fn>(dlsym(RTLD_NEXT,"SDL_CreateWindow"));
    return original(title,x,y,std::getenv("RR_TEST_STORAGE_ROOTS")?640:width,std::getenv("RR_TEST_STORAGE_ROOTS")?480:height,flags);
}
