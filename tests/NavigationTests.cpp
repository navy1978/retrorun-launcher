#include "app/Navigation.h"
#include "i18n/Messages.h"
#include "ui/ShellView.h"
#include <SDL_image.h>
#include <filesystem>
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
        navigation.select(Section::Favorites);
        require(navigation.section()==Section::Favorites,"Explicit section resume failed");
        navigation.select(Section::Systems);
        navigation.previous(); require(navigation.section()==Section::Tools,"Left wrap failed");
        for (const auto section:{Section::Systems,Section::Favorites,Section::Activity,Section::Extra,Section::Tools}) {
            navigation.select(section);
            require(!navigation.back() && navigation.section()==section,"B must preserve every top-level section");
        }
        navigation.select(Section::Systems);
        navigation.next(); require(navigation.section()==Section::Favorites,"Right did not select Favorites");
        navigation.next(); require(navigation.section()==Section::Activity,"Right did not select Activity");
        navigation.next(); require(navigation.section()==Section::Extra,"Right did not select X-TRA");
        navigation.next(); require(navigation.section()==Section::Tools,"Right did not select Tools");
        navigation.next(); require(navigation.section()==Section::Systems,"Right wrap failed");
        require(navigation.setHiddenTabs(Navigation::tabBit(0)|Navigation::tabBit(1))
                && navigation.section()==Section::Activity,"Hiding the active tab must advance to a visible tab");
        navigation.previous();require(navigation.section()==Section::Tools,"Left wrap reached a hidden tab");
        navigation.next();require(navigation.section()==Section::Activity,"Right wrap reached a hidden tab");
        navigation.setHiddenTabs(Navigation::allTabs^Navigation::tabBit(4));
        navigation.next();require(navigation.section()==Section::Tools,"A single visible tab must remain navigable");
        navigation.setHiddenTabs(Navigation::allTabs);
        navigation.next();require(navigation.section()==Section::Systems,"An invalid mask must restore the default tabs");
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
        auto backgroundFrame=[&](Uint32 now,SDL_Color tint){
            SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);
            shell.renderBackground(renderer,640,480,tint,now);
            std::vector<Uint32> pixels(640*480);
            require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,"Background readback failed");
            return pixels;
        };
        const SDL_Color accent{216,42,145,255};
        const auto plain=backgroundFrame(0,{0,0,0,0});
        const auto drift=backgroundFrame(0,accent);
        require(drift.front()!=plain.front() && drift.back()!=plain.back(),"Background gradient does not cover the screen");
        require(backgroundFrame(4500,accent)!=drift,"Background gradient should drift");
        require(backgroundFrame(4500,accent)==backgroundFrame(13500,accent),"Background should retrace its path");
        require(backgroundFrame(18000,accent)==drift,"Changing drift direction must preserve the origin");
        auto capture=[&](Section section) {
            SDL_SetRenderDrawColor(renderer,18,18,22,255); SDL_RenderClear(renderer);
            shell.renderSection(renderer,640,480,section);
            shell.renderNavigation(renderer,640,480,section);
            shell.renderFooter(renderer,640,480,section==Section::Tools?ControlHints::Context::Tools:
                section==Section::Favorites?ControlHints::Context::Favorites:ControlHints::Context::Systems);
            shell.renderToast(renderer,640,480);
            std::vector<Uint32> pixels(640*480);
            require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,"Readback failed");
            return pixels;
        };
        const auto first=capture(Section::Tools);
        if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR"))
            require(IMG_SavePNG(surface,(std::filesystem::path(directory)/"tools.png").c_str())==0,"Tools preview failed");
        require((first[30*640+560]&0x00ffffff)==0x00c30019,"Selected tab must have a red underline");
        require((first[30*640+200]&0x00ffffff)!=0x00c30019,"Inactive tab must not have a red highlight");
        require((first[476*640+500]&0x00ffffff)!=0x00c30019,"Navigation must not remain at the bottom");
        for(const auto section:{Section::Systems,Section::Favorites,Section::Activity,Section::Extra,Section::Tools}) {
            const auto pixels=capture(section);
            for(int i=0;i<5;++i) {
                const int x=20+120*i+60;
                require(((pixels[30*640+x]&0xffffff)==0xc30019)==(i==(section==Section::Tools?4:section==Section::Extra?3:static_cast<int>(section))),
                        "Only the active first/middle/last tab must have an underline");
                require((pixels[6*640+x]&0xffffff)!=0xc30019,"Active tab must not be a filled rectangle");
            }
        }
        SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);
        shell.renderNavigation(renderer,640,480,Section::Activity,Navigation::tabBit(0)|Navigation::tabBit(1));
        require((static_cast<Uint32*>(surface->pixels)[30*surface->pitch/4+120]&0xffffff)==0xc30019,
                "The first visible tab must occupy the first cell");
        require((static_cast<Uint32*>(surface->pixels)[30*surface->pitch/4+320]&0xffffff)!=0xc30019,
                "Hidden tabs left empty cells in the navigation rail");
        shell.nextTool();
        require(first!=capture(Section::Tools),"Tools highlight did not change");
        const int selected=shell.selectedTool();
        capture(Section::Favorites); capture(Section::Activity);
        require(shell.selectedTool()==selected,"Changing section lost Tools selection");
        shell.previousTool(); require(shell.selectedTool()==0,"Tools navigation failed");
        const auto english=capture(Section::Tools);
        require(Messages::select("it",RETRORUN_TEST_LOCALE_DIR),"Italian catalog unavailable");
        require(capture(Section::Tools)!=english,"Language change did not update cached labels");
        require(shell.selectedTool()==0,"Language change lost selected tool");
        require(Messages::select("en",RETRORUN_TEST_LOCALE_DIR),"English selection failed");
        require(capture(Section::Tools)==english,"Switching back did not restore English labels");
        for(const auto* code:{"es","fr","nl","de","pt"}){
            require(Messages::select(code,RETRORUN_TEST_LOCALE_DIR),"New catalog unavailable");
            require(capture(Section::Tools)!=english,"New language did not update menu labels");
            require(shell.selectedTool()==0,"Translation changed menu selection");
        }
        require(Messages::select("en",RETRORUN_TEST_LOCALE_DIR),"English fallback unavailable");
        shell.setToastAnimationsEnabled(false);
        shell.showToast("Added to favorites",100);
        require(capture(Section::Tools)!=english,"Action toast not visible");
        require(!shell.updateToast(4099) && shell.updateToast(4100),"Toast timeout boundary wrong");
        require(capture(Section::Tools)==english,"Expired toast left content behind");
        shell.showToast("Settings saved",3000);shell.showToast("Removed from favorites",3100);
        require(!shell.updateToast(6999) && shell.updateToast(7000),"Queued toast did not start");
        for(const int id:{9,13,8,7,6,5,4,2,1}){shell.previousTool();require(shell.selectedTool()==id,"Tools display order changed");}
        shell.nextTool();require(shell.selectedTool()==2,"File Manager navigation failed");
        for(int i=2;i<ShellView::toolCount;++i)shell.nextTool();
        require(shell.selectedTool()==0,"Tools wrapping failed");
        capture(Section::Extra);require(shell.selectedTool()==3,"X-TRA must start with Media");
        shell.nextTool();require(shell.selectedTool()==10,"Free Games missing from X-TRA");
        shell.nextTool();require(shell.selectedTool()==11,"Demo Scene missing from X-TRA");
        shell.nextTool();require(shell.selectedTool()==12,"Ports missing from X-TRA");
        shell.nextTool();require(shell.selectedTool()==3,"X-TRA wrapping failed");
        capture(Section::Tools);require(shell.selectedTool()==0,"X-TRA changed Tools selection");

        for (const auto context:{ControlHints::Context::Games,ControlHints::Context::Menu,
                ControlHints::Context::Info,ControlHints::Context::Back,ControlHints::Context::Credits,
                ControlHints::Context::CreditsFast,ControlHints::Context::Scraping,
                ControlHints::Context::Result,ControlHints::Context::Busy}) {
            shell.renderFooter(renderer,640,480,context);
            shell.renderFooter(renderer,640,480,context);
        }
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
