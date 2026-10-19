#include "ui/VolumeOverlay.h"
#include <SDL_image.h>
#include <iostream>
#include <stdexcept>
#include <vector>

static void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv)
{
    try {
        SDL_setenv("SDL_VIDEODRIVER","dummy",1);
        require(SDL_Init(SDL_INIT_VIDEO)==0 && TTF_Init()==0,"SDL init failed");
        IMG_Init(IMG_INIT_PNG);
        auto* surface=SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888);
        require(surface!=nullptr,"Surface failed");
        auto* renderer=SDL_CreateSoftwareRenderer(surface);require(renderer!=nullptr,"Renderer failed");
        VolumeOverlay overlay;
        auto capture=[&] {
            SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);
            overlay.render(renderer,640,480);
            std::vector<Uint32> pixels(640*480);
            require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,"Readback failed");return pixels;
        };
        const auto closed=capture();
        overlay.show(60,100);const auto visible=capture();
        require(visible!=closed && overlay.visible(),"Volume notification not visible");
        bool icon=false;for(int y=408;y<436;++y)for(int x=202;x<230;++x)
            icon=icon || visible[y*640+x]!=0xff0c0c10u;
        require(icon,"Theme volume icon missing");
        require(visible[422*640+250]==0xffe6001eu && visible[422*640+370]==0xff414146u,"Bar level incorrect");
        if(argc>1)require(IMG_SavePNG(surface,argv[1])==0,"Preview failed");
        require(!overlay.update(1899),"Volume hid too soon");
        overlay.show(60,1800);require(!overlay.update(1900),"Repeated key failed to extend lifetime");
        require(overlay.update(3600) && !overlay.visible(),"Volume did not expire");
        require(capture()==closed,"Expired overlay left pixels behind");
        overlay.show(0,4000);const auto muted=capture();
        require(muted[422*640+250]==0xff414146u,"Zero volume bar not empty");
        overlay.show(100,4100);require(capture()[422*640+370]==0xffe6001eu,"Full bar incorrect");
        overlay.show(-1,4200);require(capture()[422*640+370]==0xffe6001eu,"Invalid level changed overlay");
        overlay.show(50,0xfffffff0u);require(overlay.update(1800),"Expiry failed across SDL tick wrap");
        overlay.show(25,5000);capture();
        overlay.clearTextures();SDL_DestroyRenderer(renderer);renderer=SDL_CreateSoftwareRenderer(surface);
        require(renderer!=nullptr,"Renderer recreation failed");capture();
        overlay.shutdown();overlay.shutdown();SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);
        IMG_Quit();TTF_Quit();SDL_Quit();
        std::cout<<"Volume overlay pixels, timeout, repeat, mute and resource lifetime passed\n";
    } catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
