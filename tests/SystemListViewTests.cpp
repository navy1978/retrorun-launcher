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
        require(!list.isAnimating(),"Static logo rows must not request continuous redraw");
        list.next();const auto selected=capture();SDL_Delay(120);
        require(capture()==selected,"Logo rows must remain static even with general animations enabled");
        for(auto transition:{SystemTransition::None,SystemTransition::Fade,SystemTransition::Slide}) {
            list.setTransition(transition);list.selectSystem("gb");list.next();list.previous();
            require(list.selectedSystem()->name=="gb" && capture()==first,"Static rows must accept navigation immediately");
        }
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
        for(const auto size:{SDL_Point{320,240},SDL_Point{640,480},SDL_Point{1280,720}}) {
            list.clearTextures();SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);
            surface=SDL_CreateRGBSurfaceWithFormat(0,size.x,size.y,32,SDL_PIXELFORMAT_ARGB8888);
            renderer=SDL_CreateSoftwareRenderer(surface);require(renderer,"Resize renderer failed");
            systems.resize(6);const char* names[]={"gb","snes","dreamcast","nes","psx","megadrive"};
            for(int i=0;i<6;++i)systems[i].name=names[i];
            list.setSystems(&systems);list.setGameCount(12);
            auto rowBounds=[&] {
                SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);
                list.render(renderer,size.x,size.y);
                std::vector<Uint32> pixels(size.x*size.y);
                require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),size.x*4)==0,"Layout readback failed");
                std::vector<SDL_Point> rows;
                const int x=std::max(16,size.x/12);
                for(int y=33;y<size.y;++y) {
                    const auto color=pixels[y*size.x+x]&0xffffff;
                    if(color!=0 && color!=0xc30019)continue;
                    const int start=y;
                    while(y+1<size.y && (pixels[(y+1)*size.x+x]&0xffffff)==color)++y;
                    rows.push_back({start,y-start+1});
                }
                return rows;
            };
            const auto systemRows=rowBounds();
            require(systemRows.size()>=2 && systemRows.size()<=6,"Visible capacity outside bounded row cache");
            for(const auto* name:{"gb","dreamcast","megadrive"}) {
                require(list.selectSystem(name),"First/middle/last selection failed");
                const auto rows=rowBounds();
                require(rows.size()==systemRows.size() && rows.front().x==systemRows.front().x && rows.back().x==systemRows.back().x,
                    "Scrolling must preserve vertically centered row positions");
            }
            list.selectSystem("gb");
            SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);list.render(renderer,size.x,size.y);
            if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR");directory)
                require(IMG_SavePNG(surface,(std::filesystem::path(directory)/("systems-"+std::to_string(size.x)+".png")).c_str())==0,"Resize preview failed");
            list.clearTextures();
            std::vector<System> categories(2);categories[0].name="auto-lastplayed";categories[1].name="imageviewer";
            list.setSystems(&categories);SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);list.render(renderer,size.x,size.y);
            const auto activityRows=rowBounds();
            require(activityRows.size()==2 && activityRows.front().y==systemRows.front().y,"Activity rows must match Systems height");
            const auto blockCenter=[](const std::vector<SDL_Point>& rows) {
                return rows.front().x+rows.back().x+rows.back().y;
            };
            require(std::abs(blockCenter(activityRows)-blockCenter(systemRows))<=1,"Activity and Systems blocks must share the same vertical center");
            categories.resize(3);categories[0].name="settings";categories[1].name="about";categories[2].name="logs";
            list.setSystems(&categories);
            const auto toolRows=rowBounds();
            require(toolRows.size()==3 && toolRows.front().y==systemRows.front().y,"Tools rows must match Systems height");
            require(std::abs(blockCenter(toolRows)-blockCenter(systemRows))<=1,"Tools block must share the vertical center");
            categories.resize(2);categories[0].name="auto-lastplayed";categories[1].name="imageviewer";
            list.setSystems(&categories);rowBounds();
            if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR");directory && size.x==640)
                require(IMG_SavePNG(surface,(std::filesystem::path(directory)/"activity-collections.png").c_str())==0,"Activity collection preview failed");
            list.setSystems(nullptr);
        }
        list.shutdown(); list.shutdown();
        SDL_DestroyRenderer(renderer); SDL_FreeSurface(surface);
        IMG_Quit(); TTF_Quit(); SDL_Quit();
        std::cout << "System list caching, navigation, renderer replacement and shutdown passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n'; return 1;
    }
}
