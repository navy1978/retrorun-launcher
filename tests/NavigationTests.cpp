#include "app/Navigation.h"
#include "ui/ShellView.h"
#include <iostream>
#include <stdexcept>
#include <vector>

static void require(bool condition,const char* message) {
    if (!condition) throw std::runtime_error(message);
}
int main(int argc,char** argv) {
    try {
        using Section=Navigation::Section;
        Navigation navigation;
        require(navigation.section()==Section::Systems,"Startup must go directly to Systems");
        require(!navigation.back() && navigation.section()==Section::Systems,"B at root must do nothing");
        navigation.previous(); require(navigation.section()==Section::Tools,"L1 wrap failed");
        require(navigation.back() && navigation.section()==Section::Systems,"B must return from Tools");
        navigation.next(); require(navigation.section()==Section::Favorites,"R1 did not select Favorites");
        navigation.next(); require(navigation.section()==Section::Activity,"R1 did not select Activity");
        navigation.next(); require(navigation.section()==Section::Tools,"R1 did not select Tools");
        navigation.next(); require(navigation.section()==Section::Systems,"R1 wrap failed");
        if (argc==2 && std::string(argv[1])=="--state-only") {
            std::cout << "Navigation state and root Back passed\n";
            return 0;
        }
        SDL_setenv("SDL_VIDEODRIVER","dummy",1);
        require(SDL_Init(SDL_INIT_VIDEO)==0 && TTF_Init()==0,"SDL/TTF init failed");
        SDL_Surface* surface=SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888);
        require(surface!=nullptr,"Surface creation failed");
        SDL_Renderer* renderer=SDL_CreateSoftwareRenderer(surface);
        require(renderer!=nullptr,"Renderer creation failed");
        ShellView shell;
        require(shell.initialize(),"Shell font unavailable");
        auto capture=[&](Section section) {
            SDL_SetRenderDrawColor(renderer,18,18,22,255); SDL_RenderClear(renderer);
            shell.renderSection(renderer,640,480,section);
            shell.renderNavigation(renderer,640,480,section);
            std::vector<Uint32> pixels(640*480);
            require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,"Readback failed");
            return pixels;
        };
        const auto first=capture(Section::Tools);
        require((first[6*640+500]&0x00ffffff)==0x00c30019,"Selected tab must have a red highlight at the top");
        require((first[6*640+200]&0x00ffffff)!=0x00c30019,"Inactive tab must not have a red highlight");
        require((first[476*640+500]&0x00ffffff)!=0x00c30019,"Navigation must not remain at the bottom");
        shell.nextTool();
        require(first!=capture(Section::Tools),"Tools highlight did not change");
        const int selected=shell.selectedTool();
        capture(Section::Favorites); capture(Section::Activity);
        require(shell.selectedTool()==selected,"Changing section lost Tools selection");
        shell.previousTool(); require(shell.selectedTool()==0,"Tools navigation failed");
        shell.clearTextures(); SDL_DestroyRenderer(renderer);
        renderer=SDL_CreateSoftwareRenderer(surface);
        require(renderer!=nullptr,"Renderer recreation failed");
        capture(Section::Tools);
        shell.shutdown(); shell.shutdown();
        SDL_DestroyRenderer(renderer); SDL_FreeSurface(surface);
        TTF_Quit(); SDL_Quit();
        std::cout << "Navigation, root Back, wrapping, rendering and lifecycle passed\n";
    } catch (const std::exception& error) { std::cerr<<error.what()<<'\n'; return 1; }
}
