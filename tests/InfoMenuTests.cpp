#include "ui/InfoMenu.h"
#include "platform/SystemInfo.h"
#include <SDL_image.h>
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
        IMG_Init(IMG_INIT_PNG);
        InfoMenu menu;
        auto capture=[&] {
            SDL_SetRenderDrawColor(renderer,18,18,22,255); SDL_RenderClear(renderer);
            menu.render(renderer,640,480);
            std::vector<Uint32> pixels(640*480);
            require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,"Readback failed");
            return pixels;
        };
        require(!menu.update(SDL_GetTicks()+10000),"Closed Quick Info must not poll");
        menu.openQuickInfo();
        require(menu.page()==InfoMenu::Page::QuickInfo && !menu.isScrolling(),"SELECT must open static Quick Info directly");
        const auto status=readQuickInfoStatus();
        require(!status.localTime.empty() && !status.localDate.empty(),"Native clock information missing");
        const auto quick=capture();
        for (int row=0;row<4;++row) {
            int visible=0;
            for (int y=137+row*35;y<162+row*35;++y) for (int x=130;x<154;++x) {
                const auto pixel=quick[y*640+x];
                if (((pixel>>16)&255)>180 && ((pixel>>8)&255)>180 && (pixel&255)>180) ++visible;
            }
            require(visible>20,"Each Quick Info row must show its own visible icon");
        }
        require(!menu.update(SDL_GetTicks()+1000),"Quick Info must throttle dynamic sampling");
        menu.handle(Action::Accept);
        require(menu.page()==InfoMenu::Page::QuickInfo,"Quick Info must remain read-only with only four status rows");
        require(quick==capture(),"Read-only Quick Info changed after Accept");
        menu.handle(Action::Up); menu.handle(Action::Down);
        require(quick==capture(),"Quick Info must not acquire a selection cursor");
        menu.handle(Action::Back);
        require(!menu.isOpen() && !menu.update(SDL_GetTicks()+10000),"B must close Quick Info and stop sampling");
        menu.open(); menu.handle(Action::Accept);
        require(menu.page()==InfoMenu::Page::Info && !menu.isScrolling(),"Info page must remain static");
        capture(); menu.handle(Action::Back); require(!menu.isOpen(),"B did not exit Info");
        require(!readSystemInformation(".").empty(),"System information is empty");
        menu.open(); menu.handle(Action::Down); menu.handle(Action::Accept);
        require(menu.page()==InfoMenu::Page::Credits && menu.isScrolling(),"Credits did not start scrolling");
        const auto first=capture();
        for (int y=120;y<408;++y) for (int x=20;x<620;++x)
            require(first[y*640+x]==0xff121216u,"Credits must start below the visible viewport");
        menu.handle(Action::Accept); require(menu.fastScrolling(),"A did not enable faster scrolling");
        SDL_Delay(450); const auto next=capture();
        require(first!=next,"Credits did not move automatically");
        bool headingRed=false;
        for (int y=120;y<408;++y) for (int x=20;x<620;++x) {
            const auto color=next[y*640+x];
            headingRed=headingRed || (((color>>16)&255)>160 && ((color>>8)&255)<80 && (color&255)<90);
        }
        require(headingRed,"Credit section heading must be red");
        SDL_Delay(450);const auto body=capture();bool bodyWhite=false;
        for (int y=120;y<408;++y) for (int x=20;x<620;++x) {
            const auto color=body[y*640+x];
            bodyWhite=bodyWhite || (((color>>16)&255)>160 && ((color>>8)&255)>160 && (color&255)>160);
        }
        require(bodyWhite,"Credit body text must stay white");
        menu.handle(Action::Accept); require(!menu.fastScrolling(),"A did not restore normal speed");
        menu.clearTextures(); SDL_DestroyRenderer(renderer);
        renderer=SDL_CreateSoftwareRenderer(surface); require(renderer!=nullptr,"Renderer recreation failed");
        capture(); menu.handle(Action::Back); require(!menu.isOpen(),"B did not exit Credits");
        menu.open(); menu.handle(Action::Down); menu.handle(Action::Accept);
        require(!menu.fastScrolling(),"New credits visit retained fast speed");
        capture(); menu.shutdown(); menu.shutdown();
        SDL_DestroyRenderer(renderer); SDL_FreeSurface(surface); IMG_Quit(); TTF_Quit(); SDL_Quit();
        std::cout << "Info, credits scrolling/speed, input and resource lifetime passed\n";
    } catch (const std::exception& error) { std::cerr<<error.what()<<'\n'; return 1; }
}
