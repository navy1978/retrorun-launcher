#include "ui/StatusBar.h"
#include <SDL_image.h>
#include <iostream>
#include <stdexcept>

static void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main() {
    try {
        SDL_setenv("SDL_VIDEODRIVER","dummy",1);
        require(SDL_Init(SDL_INIT_VIDEO)==0 && TTF_Init()==0,"SDL/TTF init failed");
        require((IMG_Init(IMG_INIT_PNG)&IMG_INIT_PNG)!=0,"PNG init failed");
        auto* surface=SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888);
        require(surface!=nullptr,"Surface failed");
        auto* renderer=SDL_CreateSoftwareRenderer(surface);require(renderer!=nullptr,"Renderer failed");
        StatusBar bar;require(bar.initialize(),"Status font failed");
        bar.update(0);bar.render(renderer,640);
        for(int i=1;i<30;++i){bar.update(i);bar.render(renderer,640);}
        bar.update(6000);bar.render(renderer,640);
        bar.clearTextures();SDL_DestroyRenderer(renderer);
        renderer=SDL_CreateSoftwareRenderer(surface);require(renderer!=nullptr,"Renderer recreation failed");
        bar.render(renderer,640);bar.shutdown();bar.shutdown();
        SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);
        IMG_Quit();TTF_Quit();SDL_Quit();
        std::cout<<"Status bar sampling/rendering and resource lifecycle passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
