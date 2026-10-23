#include "ui/FileImage.h"
#include <SDL.h>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <iostream>
#include <unistd.h>
namespace fs=std::filesystem;
void require(bool condition,const char* text){if(!condition)throw std::runtime_error(text);}
int main(){
    const auto root=fs::temp_directory_path()/("retrorun-file-image-"+std::to_string(getpid()));fs::create_directories(root);
    struct Cleanup{fs::path root;~Cleanup(){std::error_code ignored;fs::remove_all(root,ignored);}} cleanup{root};
    try{
        require(SDL_Init(0)==0 && (IMG_Init(IMG_INIT_PNG|IMG_INIT_JPG)&(IMG_INIT_PNG|IMG_INIT_JPG))==(IMG_INIT_PNG|IMG_INIT_JPG),"Image codecs unavailable");
        for(const SDL_Point size: {SDL_Point{32,64},SDL_Point{64,32},SDL_Point{48,48}}){
            auto* source=SDL_CreateRGBSurfaceWithFormat(0,size.x,size.y,32,SDL_PIXELFORMAT_RGBA32);require(source,"Surface allocation");SDL_FillRect(source,nullptr,SDL_MapRGBA(source->format,255,255,255,255));
            const auto file=root/(std::to_string(size.x)+".png");require(IMG_SavePNG(source,file.c_str())==0,"PNG save");auto* loaded=readFileImage(file);require(loaded && loaded->w==size.x && loaded->h==size.y,"PNG size/orientation preservation");SDL_FreeSurface(loaded);
            const auto jpg=root/(std::to_string(size.x)+".jpg");require(IMG_SaveJPG(source,jpg.c_str(),85)==0,"JPEG save");loaded=readFileImage(jpg);require(loaded && loaded->w==size.x && loaded->h==size.y,"JPEG safe header parsing");SDL_FreeSurface(loaded);
            const auto bmp=root/(std::to_string(size.x)+".bmp");require(SDL_SaveBMP(source,bmp.c_str())==0,"BMP save");loaded=readFileImage(bmp);require(loaded && loaded->w==size.x && loaded->h==size.y,"BMP size preservation");SDL_FreeSurface(loaded);SDL_FreeSurface(source);
        }
        require(!readFileImage(root/"missing.png"),"Missing image accepted");
        std::ofstream(root/"corrupted.png")<<"not an image";require(!readFileImage(root/"corrupted.png"),"Corrupt image accepted");
        std::string huge(26,'\0');huge.replace(0,8,std::string("\x89PNG\r\n\x1a\n",8));huge[16]=1;huge[20]=1;std::ofstream(root/"huge.png",std::ios::binary).write(huge.data(),huge.size());require(!readFileImage(root/"huge.png"),"Oversized decoded image accepted");
        fs::create_symlink(root/"32.png",root/"linked.png");require(!readFileImage(root/"linked.png"),"Symlink image followed");
        IMG_Quit();SDL_Quit();std::cout<<"Bounded PNG/JPEG/BMP portrait/landscape/square, missing, corruption and dimensions passed\n";
    }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
