#include "ui/StatusBar.h"
#include <SDL_image.h>
#include <iostream>
#include <stdexcept>
#include <filesystem>
#include <array>

static void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv) {
    try {
        SDL_setenv("SDL_VIDEODRIVER","dummy",1);
        require(SDL_Init(SDL_INIT_VIDEO)==0 && TTF_Init()==0,"SDL/TTF init failed");
        require((IMG_Init(IMG_INIT_PNG)&IMG_INIT_PNG)!=0,"PNG init failed");
        auto* surface=SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888);
        require(surface!=nullptr,"Surface failed");
        auto* renderer=SDL_CreateSoftwareRenderer(surface);require(renderer!=nullptr,"Renderer failed");
        const auto assets=std::filesystem::path(__FILE__).parent_path().parent_path()/"resources/themes/default/icons/status";
        for (const char* name : {"battery.png","wifi.png","clock.png","calendar.png"}) {
            SDL_Surface* icon=IMG_Load((assets/name).c_str());
            require(icon && icon->w==32 && icon->h==32,"Status PNG missing or wrong dimensions");
            SDL_Surface* rgba=SDL_ConvertSurfaceFormat(icon,SDL_PIXELFORMAT_RGBA32,0);SDL_FreeSurface(icon);
            require(rgba!=nullptr,"Status PNG conversion failed");
            int visible=0;
            for(int y=0;y<rgba->h;++y) for(int x=0;x<rgba->w;++x) {
                auto* pixel=static_cast<Uint8*>(rgba->pixels)+y*rgba->pitch+x*4;
                if(pixel[3]>100 && pixel[0]>180 && pixel[1]>180 && pixel[2]>180) ++visible;
            }
            SDL_FreeSurface(rgba);
            require(visible>40,"Status PNG must contain visible light strokes, not be empty or black");
        }
        StatusBar bar;require(bar.initialize(),"Status font failed");
        SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);
        bar.update(0);bar.render(renderer,640);
        for(const SDL_Rect& area : {SDL_Rect{20,4,20,20},SDL_Rect{20,26,16,16},SDL_Rect{536,4,20,20}}) {
            std::array<Uint8,20*20*4> pixels{};
            require(SDL_RenderReadPixels(renderer,&area,SDL_PIXELFORMAT_RGBA32,pixels.data(),area.w*4)==0,
                    "Status icon readback failed");
            int visible=0;
            for(int i=0;i<area.w*area.h;++i)
                // Offline Wi-Fi is intentionally dimmed, but still must be
                // visibly lighter than the dark (18,18,22) background.
                if(pixels[i*4]>60 && pixels[i*4+1]>60 && pixels[i*4+2]>60) ++visible;
            require(visible>10,"Status icon is not visible in the actual rendered header");
        }
        if(argc>1) require(IMG_SavePNG(surface,argv[1])==0,"Status preview save failed");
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
