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
        for (const auto section:{Section::Systems,Section::Favorites,Section::Activity,Section::Tools}) {
            navigation.select(section);
            require(!navigation.back() && navigation.section()==section,"B must preserve every top-level section");
        }
        navigation.select(Section::Systems);
        navigation.next(); require(navigation.section()==Section::Favorites,"Right did not select Favorites");
        navigation.next(); require(navigation.section()==Section::Activity,"Right did not select Activity");
        navigation.next(); require(navigation.section()==Section::Tools,"Right did not select Tools");
        navigation.next(); require(navigation.section()==Section::Systems,"Right wrap failed");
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
        require((first[30*640+500]&0x00ffffff)==0x00c30019,"Selected tab must have a red underline");
        require((first[30*640+200]&0x00ffffff)!=0x00c30019,"Inactive tab must not have a red highlight");
        require((first[476*640+500]&0x00ffffff)!=0x00c30019,"Navigation must not remain at the bottom");
        for(const auto section:{Section::Systems,Section::Favorites,Section::Activity,Section::Tools}) {
            const auto pixels=capture(section);
            for(int i=0;i<4;++i) {
                const int x=20+150*i+75;
                require(((pixels[30*640+x]&0xffffff)==0xc30019)==(i==static_cast<int>(section)),
                        "Only the active first/middle/last tab must have an underline");
                require((pixels[6*640+x]&0xffffff)!=0xc30019,"Active tab must not be a filled rectangle");
            }
        }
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
        require(!shell.updateToast(2299) && shell.updateToast(2300),"Toast timeout boundary wrong");
        require(capture(Section::Tools)==english,"Expired toast left content behind");
        shell.showToast("Settings saved",3000);shell.showToast("Removed from favorites",3100);
        require(!shell.updateToast(5200) && shell.updateToast(5300),"Last-action coalescing failed");
        shell.previousTool(); require(shell.selectedTool()==10,"Free Games entry unreachable");
        shell.previousTool(); require(shell.selectedTool()==9,"About entry unreachable");
        shell.previousTool(); require(shell.selectedTool()==8,"Logs entry unreachable");
        shell.previousTool(); require(shell.selectedTool()==7,"Emulator tests entry unreachable");
        shell.previousTool(); require(shell.selectedTool()==6,"Diagnostics entry unreachable");
        shell.previousTool(); require(shell.selectedTool()==5,"Backup & Restore entry unreachable");
        shell.previousTool(); require(shell.selectedTool()==4,"Scripts entry unreachable");
        shell.previousTool(); require(shell.selectedTool()==3,"Media entry unreachable");
        shell.previousTool(); require(shell.selectedTool()==2,"Internet Archive entry unreachable");
        shell.previousTool(); require(shell.selectedTool()==1,"File Manager entry unreachable");
        shell.nextTool(); require(shell.selectedTool()==2,"Internet Archive entry unreachable");
        for(int i=2;i<ShellView::toolCount;++i) shell.nextTool();
        require(shell.selectedTool()==0,"Tools wrapping failed");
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
