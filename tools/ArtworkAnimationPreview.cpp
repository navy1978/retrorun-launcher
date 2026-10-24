#include "ui/ShellView.h"
#include <SDL_image.h>
#include <filesystem>
#include <iostream>
#include <stdexcept>

// Build-test-only 640x480 preview; uses approved cached artwork and the real
// Tools renderer. Frames are diagnostics, never shipped as animated UI assets.
int main(int argc,char** argv){
    try{
        if(argc!=2)throw std::runtime_error("Usage: artwork-animation-preview OUTPUT_DIRECTORY");
        const std::filesystem::path output=argv[1];std::filesystem::create_directories(output);
        SDL_setenv("SDL_VIDEODRIVER","dummy",1);
        if(SDL_Init(SDL_INIT_VIDEO) || TTF_Init() || !(IMG_Init(IMG_INIT_PNG)&IMG_INIT_PNG))throw std::runtime_error("SDL preview unavailable");
        auto* surface=SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888);
        auto* renderer=surface?SDL_CreateSoftwareRenderer(surface):nullptr;
        if(!renderer)throw std::runtime_error("Cannot create preview renderer");
        ShellView shell;if(!shell.initialize())throw std::runtime_error("Preview font unavailable");
        shell.setArtworkAnimationsEnabled(true);
        Uint32 current=0;shell.updateArtworkAnimation(0,true);
        for(const Uint32 time:{0u,50u,100u,150u,220u,1200u,5900u,6300u}){
            while(current<time){current=std::min(time,current+16);shell.updateArtworkAnimation(current,true);}
            SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);
            shell.renderSection(renderer,640,480,Navigation::Section::Tools);
            shell.renderNavigation(renderer,640,480,Navigation::Section::Tools);
            shell.renderFooter(renderer,640,480,ControlHints::Context::Tools);
            if(IMG_SavePNG(surface,(output/("artwork-"+std::to_string(time)+"ms.png")).c_str()))throw std::runtime_error("Cannot save preview frame");
        }
        for(int tool=0;tool<ShellView::toolCount;++tool){
            shell.setArtworkAnimationsEnabled(false);shell.setArtworkAnimationsEnabled(true);
            shell.renderSection(renderer,640,480,Navigation::Section::Tools);
            const unsigned profiles[]={5,6,7,8,9,4,10};
            const Uint32 end=current+Uint32((5.02f-profiles[tool]*.17f)*1000);
            while(current<end){current=std::min(end,current+16);shell.updateArtworkAnimation(current,true);}
            SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);
            shell.renderSection(renderer,640,480,Navigation::Section::Tools);
            shell.renderNavigation(renderer,640,480,Navigation::Section::Tools);
            shell.renderFooter(renderer,640,480,ControlHints::Context::Tools);
            if(IMG_SavePNG(surface,(output/("profile-tool-"+std::to_string(tool)+".png")).c_str()))throw std::runtime_error("Cannot save profile frame");
            shell.nextTool();
        }
        shell.shutdown();SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);IMG_Quit();TTF_Quit();SDL_Quit();
        std::cout<<"640x480 acquisition/idle/scan and seven Tools profile frames saved\n";
    }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
