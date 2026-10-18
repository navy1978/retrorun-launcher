#include "ui/InfoMenu.h"
#include "platform/SystemInfo.h"
#include <iostream>
#include <stdexcept>
#include <vector>

static void require(bool value,const char* message) {
    if (!value) throw std::runtime_error(message);
}
int main() {
    try {
        using Action=InfoMenu::Action;
        SDL_setenv("SDL_VIDEODRIVER","dummy",1);
        require(SDL_Init(SDL_INIT_VIDEO)==0 && TTF_Init()==0,"SDL/TTF init failed");
        SDL_Surface* surface=SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888);
        require(surface!=nullptr,"Surface creation failed");
        SDL_Renderer* renderer=SDL_CreateSoftwareRenderer(surface);
        require(renderer!=nullptr,"Renderer creation failed");
        InfoMenu menu;
        auto capture=[&] {
            SDL_SetRenderDrawColor(renderer,18,18,22,255); SDL_RenderClear(renderer);
            menu.render(renderer,640,480);
            std::vector<Uint32> pixels(640*480);
            require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,"Readback failed");
            return pixels;
        };
        menu.open(); menu.handle(Action::Accept);
        require(menu.page()==InfoMenu::Page::Info && !menu.isScrolling(),"Info page must remain static");
        capture(); menu.handle(Action::Back); require(!menu.isOpen(),"B did not exit Info");
        require(!readSystemInformation(".").empty(),"System information is empty");
        menu.open(); menu.handle(Action::Down); menu.handle(Action::Accept);
        require(menu.page()==InfoMenu::Page::Credits && menu.isScrolling(),"Credits did not start scrolling");
        const auto first=capture(); SDL_Delay(150); const auto next=capture();
        require(first!=next,"Credits did not move automatically");
        menu.handle(Action::Accept); require(menu.fastScrolling(),"A did not enable faster scrolling");
        SDL_Delay(100); capture();
        menu.handle(Action::Accept); require(!menu.fastScrolling(),"A did not restore normal speed");
        menu.clearTextures(); SDL_DestroyRenderer(renderer);
        renderer=SDL_CreateSoftwareRenderer(surface); require(renderer!=nullptr,"Renderer recreation failed");
        capture(); menu.handle(Action::Back); require(!menu.isOpen(),"B did not exit Credits");
        menu.open(); menu.handle(Action::Down); menu.handle(Action::Accept);
        require(!menu.fastScrolling(),"New credits visit retained fast speed");
        capture(); menu.shutdown(); menu.shutdown();
        SDL_DestroyRenderer(renderer); SDL_FreeSurface(surface); TTF_Quit(); SDL_Quit();
        std::cout << "Info, credits scrolling/speed, input and resource lifetime passed\n";
    } catch (const std::exception& error) { std::cerr<<error.what()<<'\n'; return 1; }
}
