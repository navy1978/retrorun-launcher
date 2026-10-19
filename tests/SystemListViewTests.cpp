#include "ui/SystemListView.h"
#include <SDL_image.h>
#include <iostream>
#include <stdexcept>
#include <vector>

static void require(bool value, const char* message) {
    if (!value) throw std::runtime_error(message);
}

int main(int argc,char** argv) {
    try {
        SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
        SDL_setenv("RETRORUN_SYSTEM_ANIMATIONS", "0", 1);
        require(SDL_Init(SDL_INIT_VIDEO) == 0 && TTF_Init() == 0, "SDL/TTF init failed");
        require((IMG_Init(IMG_INIT_PNG)&IMG_INIT_PNG)!=0,"PNG init failed");
        SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888);
        require(surface != nullptr,"Surface creation failed");
        SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(surface);
        require(renderer != nullptr,"Renderer creation failed");
        SystemListView list;
        require(list.initialize(),"Font initialization failed");
        std::vector<System> systems(2);
        systems[0].name="gb"; systems[0].fullName="Game Boy";
        systems[1].name="snes"; systems[1].fullName="Super Nintendo";
        list.setSystems(&systems);
        auto capture = [&] {
            SDL_SetRenderDrawColor(renderer,18,18,22,255); SDL_RenderClear(renderer);
            list.render(renderer,640,480);
            std::vector<Uint32> pixels(640*480);
            require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,"Readback failed");
            SDL_RenderPresent(renderer);
            return pixels;
        };
        const auto first = capture();
        if (argc>1) require(IMG_SavePNG(surface,argv[1])==0,"System preview save failed");
        require(capture()==first,"Cached labels changed their rendered appearance");
        list.next(); require(list.selectedSystem()->name=="snes","Down navigation did not select next system");
        require(capture()!=first,"Selection did not update cached labels");
        require(list.selectSystem("gb"),"Selection restore failed");
        require(capture()==first,"Restoring selection corrupted cached labels");
        list.clearTextures(); SDL_DestroyRenderer(renderer);
        renderer=SDL_CreateSoftwareRenderer(surface);
        require(renderer != nullptr,"Renderer recreation failed");
        require(capture()==first,"Texture recreation changed appearance");
        list.setAnimationsEnabled(true);
        require(list.isAnimating(),"Enabled effects must request continuous redraw");
        list.next();
        const auto moving=capture();
        SDL_Delay(120);
        require(capture()!=moving,"System transition did not advance");
        SDL_Delay(180);
        list.setAnimationsEnabled(false);
        require(!list.isAnimating(),"Disabled effects must allow idle rendering");
        require(list.selectSystem("gb") && capture()==first,"Disabling effects did not restore static layout");
        list.setAnimationsEnabled(true);list.setTransition(SystemTransition::None);
        list.selectSystem("gb");list.next();list.previous();
        require(list.selectedSystem()->name=="gb","None must switch immediately without a transition input lock");
        list.setTransition(SystemTransition::Fade);list.next();const auto fadeStart=capture();
        SDL_Delay(120);const auto fadeMiddle=capture();require(fadeMiddle!=fadeStart,"Fade did not advance");
        SDL_Delay(180);require(capture()!=fadeStart,"Fade did not reach the next system");
        list.setAnimationsEnabled(false);list.setTransition(SystemTransition::Slide);
        systems.resize(12);
        for (std::size_t i=2;i<systems.size();++i) { systems[i].name="system"+std::to_string(i); systems[i].fullName="Additional system "+std::to_string(i); }
        list.setSystems(&systems);
        require(list.selectSystem("system11"),"Offscreen selection restore failed");
        capture();
        list.next(); require(list.selectedSystem()->name=="gb","List navigation did not wrap");
        capture();
        systems.resize(1); list.setSystems(&systems);
        list.next(); require(list.selectedSystem()->name=="gb","Single-system selection changed");
        capture();
        list.setGameCount(1); const auto oneGame=capture();
        list.setGameCount(10); const auto tenGames=capture();
        require(oneGame!=tenGames,"Games count did not update cached label");
        require(capture()==tenGames,"Static game count changed without an update");
        list.next(); require(capture()==tenGames,"Single-system navigation changed game count");
        list.setGameCount(std::nullopt);
        require(capture()!=tenGames,"Unavailable count must not retain old total");
        systems.clear(); list.setSystems(&systems); capture();
        list.shutdown(); list.shutdown();
        SDL_DestroyRenderer(renderer); SDL_FreeSurface(surface);
        IMG_Quit(); TTF_Quit(); SDL_Quit();
        std::cout << "System list caching, navigation, renderer replacement and shutdown passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n'; return 1;
    }
}
