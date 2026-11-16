#include "ui/SystemListView.h"
#include "ui/ShellView.h"
#include "ui/ThemeAssets.h"
#include <unistd.h>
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
        for(const char* name:{"settings","about","logs","scripts","file-manager","auto-lastplayed","imageviewer","auto-retroachievements","continue-playing","internet","diagnostics"}){
            const auto file=defaultThemeDirectory()/"icons/menu"/(std::string(name)+".png");
            auto* decoded=IMG_Load(file.c_str());require(decoded,"Menu icon PNG is missing/invalid");
            auto* rgba=SDL_ConvertSurfaceFormat(decoded,SDL_PIXELFORMAT_RGBA32,0);SDL_FreeSurface(decoded);require(rgba,"Menu icon conversion failed");
            require(rgba->w==256 && rgba->h==256,"Menu icon exports must share a square canvas");
            int visible=0,transparent=0;
            for(int y=0;y<rgba->h;++y)for(int x=0;x<rgba->w;++x){
                const auto* pixel=static_cast<const Uint8*>(rgba->pixels)+y*rgba->pitch+x*4;
                if(pixel[3]){++visible;require(pixel[0]==255 && pixel[1]==255 && pixel[2]==255,"Menu icons must allow theme modulation");}
                else ++transparent;
            }
            SDL_FreeSurface(rgba);require(visible>1000 && transparent>1000,"Menu icon drawing disappeared during SVG export");
        }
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
        systems.resize(1);systems[0].name="pc";systems[0].fullName="PC";list.setSystems(&systems);
        const auto pcLogo=capture();
        systems[0].name="dos";list.setSystems(&systems);
        require(capture()==pcLogo,"DOS must reuse the existing PC logo instead of a text label");
        systems.resize(2);systems[0].name="gb";systems[0].fullName="Game Boy";
        systems[1].name="snes";systems[1].fullName="Super Nintendo";list.setSystems(&systems);
        capture();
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
        list.setAnimationsEnabled(true);SDL_Delay(310);
        require(!list.isAnimating(),"Selection pulse must stop after its finite duration");
        list.next();require(list.isAnimating(),"Selection pulse did not start");SDL_Delay(310);
        const auto selected=capture();SDL_Delay(120);
        require(capture()==selected,"Logo rows must remain static even with general animations enabled");
        list.setAnimationsEnabled(false); // Static-layout assertions exclude the separately tested arrow pulse.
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
            systems.clear();list.setSystems(&systems);
            list.setEmptyHelp("/storage/roms/gb");
            SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);
            list.render(renderer,size.x,size.y);
            std::vector<Uint32> emptyPixels(size.x*size.y);
            require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,emptyPixels.data(),size.x*4)==0,"Empty help readback failed");
            int helpRows=0;bool previousInk=false;
            for(int y=0;y<size.y;++y) {
                bool ink=false;
                for(int x=0;x<size.x;++x)ink|=(emptyPixels[y*size.x+x]&0xffffff)!=0x121216;
                if(ink)require(y>32 && y<size.y-ControlHints::height,"Empty help overlaps tabs/footer");
                if(ink && !previousInk)++helpRows;
                previousInk=ink;
            }
            require(helpRows>=6,"Empty help instructions/example are missing or overlapping");
            if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR");directory)
                require(IMG_SavePNG(surface,(std::filesystem::path(directory)/("empty-systems-"+std::to_string(size.x)+".png")).c_str())==0,"Empty help preview failed");
            systems.resize(6);const char* names[]={"gb","snes","dreamcast","nes","psx","megadrive"};
            for(int i=0;i<6;++i)systems[i].name=names[i];
            list.setSystems(&systems);list.setGameCount(12);
            auto rowBounds=[&] {
                std::vector<SDL_Point> rows;
                const auto original=list.selectedSystem()->name;
                do {
                    SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);
                    list.render(renderer,size.x,size.y);
                    std::vector<Uint32> pixels(size.x*size.y);
                    require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),size.x*4)==0,"Layout readback failed");
                    const int x=std::max(16,size.x/12)+std::clamp(size.x/128,2,8)+1;
                    for(int y=33;y<size.y;++y) {
                        if((pixels[y*size.x+x]&0xffffff)!=0xc30019)continue;
                        const int start=y;
                        while(y+1<size.y && (pixels[(y+1)*size.x+x]&0xffffff)==0xc30019)++y;
                        if(std::none_of(rows.begin(),rows.end(),[&](SDL_Point row){return row.x==start;}))rows.push_back({start,y-start+1});
                    }
                    list.next();
                }while(list.selectedSystem()->name!=original);
                std::sort(rows.begin(),rows.end(),[](SDL_Point a,SDL_Point b){return a.x<b.x;});
                return rows;
            };
            int leftAnchor=-1;
            auto verifyVisibleLeft=[&] {
                SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);
                list.render(renderer,size.x,size.y);
                std::vector<Uint32> pixels(size.x*size.y);
                require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),size.x*4)==0,"Alignment readback failed");
                const int margin=std::max(16,size.x/12);
                int first=-1,last=-1;
                for(int y=33;y<size.y-ControlHints::height;++y)if((pixels[y*size.x+margin+std::clamp(size.x/128,2,8)+1]&0xffffff)==0xc30019){if(first<0)first=y;last=y;}
                require(first>=0 && last>first,"Selected row accent missing");
                int inkLeft=size.x,inkRight=-1,inkTop=size.y,inkBottom=-1;
                for(int y=first;y<=last;++y)for(int x=margin+std::clamp(size.x/128,2,8);x<size.x-margin;++x){
                    const auto pixel=pixels[y*size.x+x];
                    if(pixel==0xc8ebebf0u)continue; // Shared scrollbar thumb, not logo ink.
                    if(((pixel>>16)&255)>65 && ((pixel>>8)&255)>65 && (pixel&255)>65){
                        inkLeft=std::min(inkLeft,x);inkRight=std::max(inkRight,x);inkTop=std::min(inkTop,y);inkBottom=std::max(inkBottom,y);
                    }
                }
                require(inkRight>=inkLeft,"Selected logo has no visible pixels");
                if(leftAnchor<0)leftAnchor=inkLeft;
                require(std::abs(inkLeft-leftAnchor)<=2,"Visible logos do not share a left anchor");
                require(inkLeft>margin && inkLeft-margin<=std::max(20,size.x/16),"Accent is disconnected from the logo");
                require(inkRight<size.x-margin && inkTop>first && inkBottom<last,"Logo clipped by row/content edge");
                return pixels;
            };
            const auto systemRows=rowBounds();
            require(systemRows.size()>=2 && systemRows.size()<=6,"Visible capacity outside bounded row cache");
            for(const auto* name:{"gb","dreamcast","megadrive"}) {
                require(list.selectSystem(name),"First/middle/last selection failed");
                const auto rows=rowBounds();
                require(rows.size()==systemRows.size() && rows.front().x==systemRows.front().x && rows.back().x==systemRows.back().x,
                    "Scrolling must preserve top-anchored row positions");
            }
            for(const char* name:{"gba","psx","megadrive","nes","dreamcast"}) {
                systems[0].name=name;list.setSystems(&systems);verifyVisibleLeft();
            }
            systems[0].name="gb";list.setSystems(&systems);
            list.selectSystem("gb");list.setGameCount(12);
            SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);list.render(renderer,size.x,size.y);
            ShellView shell;require(shell.initialize(),"Preview shell initialization failed");
            shell.renderNavigation(renderer,size.x,size.y,Navigation::Section::Systems);
            shell.renderFooter(renderer,size.x,size.y,ControlHints::Context::Systems);
            if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR");directory)
                require(IMG_SavePNG(surface,(std::filesystem::path(directory)/("systems-"+std::to_string(size.x)+".png")).c_str())==0,"Resize preview failed");
            shell.shutdown();
            list.clearTextures();
            std::vector<System> categories(2);categories[0].name="auto-lastplayed";categories[1].name="imageviewer";
            list.configureConsoleArtwork(defaultThemeDirectory(),"activity");
            list.setSystems(&categories);SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);list.render(renderer,size.x,size.y);
            verifyVisibleLeft();list.next();verifyVisibleLeft();list.previous();
            const auto activityRows=rowBounds();
            require(activityRows.size()==2 && activityRows.front().y==systemRows.front().y,"Activity rows must match Systems height");
            require(activityRows.front().x==systemRows.front().x,"Activity and Systems must share the top anchor");
            categories.resize(3);categories[0].name="settings";categories[1].name="about";categories[2].name="logs";
            list.configureConsoleArtwork(defaultThemeDirectory(),"tools");
            list.setSystems(&categories);
            verifyVisibleLeft();list.next();verifyVisibleLeft();list.next();verifyVisibleLeft();
            const auto toolRows=rowBounds();
            require(toolRows.size()==3 && toolRows.front().y==systemRows.front().y,"Tools rows must match Systems height");
            require(toolRows.front().x==systemRows.front().x,"Tools and Systems must share the top anchor");
            categories.resize(2);categories[0].name="auto-lastplayed";categories[1].name="imageviewer";
            list.configureConsoleArtwork(defaultThemeDirectory(),"activity");
            list.setSystems(&categories);verifyVisibleLeft();
            ShellView activityShell;require(activityShell.initialize(),"Activity preview shell failed");
            activityShell.renderNavigation(renderer,size.x,size.y,Navigation::Section::Activity);
            activityShell.renderFooter(renderer,size.x,size.y,ControlHints::Context::Activity);
            if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR");directory && size.x==640)
                require(IMG_SavePNG(surface,(std::filesystem::path(directory)/"activity-collections.png").c_str())==0,"Activity collection preview failed");
            activityShell.shutdown();
            list.setSystems(nullptr);
        }
        list.clearTextures();SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);
        surface=SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888);
        renderer=SDL_CreateSoftwareRenderer(surface);require(renderer,"Padding test renderer failed");
        {
            SystemListView menu;require(menu.initialize(),"Icon/text menu initialization failed");
            menu.configureConsoleArtwork(defaultThemeDirectory(),"activity");menu.useMenuLabels(defaultThemeDirectory());
            std::vector<System> items(4);
            const char* ids[]={"auto-lastplayed","imageviewer","auto-retroachievements","continue-playing"};
            const char* names[]={"Last played","Screenshots","RetroAchievements","Continue Playing"};
            for(int i=0;i<4;++i){items[i].name=ids[i];items[i].fullName=names[i];}
            menu.setSystems(&items);SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);menu.render(renderer,640,480);
            ShellView shell;require(shell.initialize(),"Menu preview shell failed");shell.renderNavigation(renderer,640,480,Navigation::Section::Activity);shell.renderFooter(renderer,640,480,ControlHints::Context::Activity);
            if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR"))require(IMG_SavePNG(surface,(std::filesystem::path(directory)/"activity-icon-text.png").c_str())==0,"Icon/text Activity preview failed");
            shell.shutdown();menu.shutdown();
        }
        const auto fixtureDirectory=defaultThemeDirectory()/"icons/systems";
        char* executablePath=SDL_GetBasePath();
        require(executablePath && fixtureDirectory.string().find(executablePath)==0,"Padding fixtures must stay in the test executable resource tree");
        SDL_free(executablePath);
        struct FixtureCleanup {std::vector<std::filesystem::path> files;~FixtureCleanup(){for(const auto& path:files){std::error_code error;std::filesystem::remove(path,error);}}} fixtures;
        std::vector<Uint32> unpadded;
        for(bool padded:{false,true}) {
            const auto name="__alignment-"+std::to_string(getpid())+(padded?"-padded":"-plain");
            const auto path=fixtureDirectory/(name+".png");
            require(!std::filesystem::exists(path),"Refusing to overwrite padding fixture");
            auto* source=SDL_CreateRGBSurfaceWithFormat(0,padded?160:80,padded?100:20,32,SDL_PIXELFORMAT_RGBA32);
            require(source,"Padding fixture allocation failed");SDL_FillRect(source,nullptr,0);
            SDL_Rect ink{padded?30:0,padded?40:0,80,20};
            SDL_FillRect(source,&ink,SDL_MapRGBA(source->format,255,255,255,255));
            fixtures.files.push_back(path);require(IMG_SavePNG(source,path.c_str())==0,"Padding fixture save failed");SDL_FreeSurface(source);
            systems.resize(1);systems[0].name=name;list.setSystems(&systems);
            const auto pixels=capture();
            if(!padded)unpadded=pixels;
            else require(pixels==unpadded,"Transparent padding changed visible logo position or scale");
            std::filesystem::remove(path);
            require(capture()==pixels,"Cached logo was re-read after fixture removal");
        }
        // The theme panel is explicitly opt-in: collection/tool lists above
        // retain their exact composition. Preview only the configured system ID.
        list.configureConsoleArtwork(defaultThemeDirectory());
        systems.resize(5);const char* previewNames[]={"gba","psx","megadrive","nes","dreamcast"};
        for(int i=0;i<5;++i){systems[i].name=previewNames[i];systems[i].fullName=previewNames[i];}
        list.setSystems(&systems);list.selectSystem("megadrive");list.setGameCount(2);
        capture();
        ShellView previewShell;require(previewShell.initialize(),"Console preview shell failed");
        previewShell.renderNavigation(renderer,640,480,Navigation::Section::Systems);
        previewShell.renderFooter(renderer,640,480,ControlHints::Context::Systems);
        if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR"))
            require(IMG_SavePNG(surface,(std::filesystem::path(directory)/"console-megadrive.png").c_str())==0,"Console preview save failed");
        previewShell.shutdown();
        auto checkWhiteLogo=[&](const char* name) {
            list.selectSystem(name);list.setGameCount(2);const auto pixels=capture();
            int rowTop=-1,rowBottom=-1;
            for(int y=64;y<410;++y)if((pixels[y*640+59]&0xffffff)==0xc30019){if(rowTop<0)rowTop=y;rowBottom=y;}
            require(rowTop>=0,"Tint test selection bar missing");
            int selectedColored=0,selectedWhite=0,otherColored=0,otherWhite=0;
            for(int y=64;y<410;++y)for(int x=68;x<315;++x) {
                const auto pixel=pixels[y*640+x];const int r=(pixel>>16)&255,g=(pixel>>8)&255,b=pixel&255;
                const bool selected=y>=rowTop && y<=rowBottom;
                const bool whiteOnAccent=std::abs(r-(195+60*g/255))<=8 && std::abs(b-(25+230*g/255))<=8;
                const bool colored=pixel!=0xffc30019u && !(selected && whiteOnAccent) && ((r>70 && g<r/2 && b<r/2) || (g>70 && b>70 && r<g/2));
                const bool white=r>70 && g>70 && b>70 && std::abs(r-g)<10 && std::abs(g-b)<10;
                if(y>=rowTop && y<=rowBottom){selectedColored+=colored;selectedWhite+=white;}
                else {otherColored+=colored;otherWhite+=white;}
            }
            require(selectedColored==0 && selectedWhite>0,"Selected logo must remain white");
            require(otherColored==0 && otherWhite>0,"Selected tint leaked into another cached logo");
            return pixels;
        };
        const auto whiteMegaDrive=checkWhiteLogo("megadrive");
        const auto gold=defaultThemeColors.active;
        const auto rgb=[](SDL_Color color){return (Uint32(color.r)<<16)|(Uint32(color.g)<<8)|color.b;};
        require(std::count_if(whiteMegaDrive.begin(),whiteMegaDrive.end(),[&](Uint32 pixel){return (pixel&0xffffff)==rgb(gold);})>0,
            "Systems preview must include its theme gold separator");
        auto statusTheme=defaultThemeColors;statusTheme.active={0,220,180,255};list.setThemeColors(statusTheme);
        const auto customStatus=capture();
        require(std::count_if(customStatus.begin(),customStatus.end(),[&](Uint32 pixel){return (pixel&0xffffff)==rgb(statusTheme.active);})>0,
            "Systems separator ignores the theme status accent");
        list.setThemeColors(defaultThemeColors);

        for(int repeat=0;repeat<8;++repeat){checkWhiteLogo("gba");require(checkWhiteLogo("megadrive")==whiteMegaDrive,"Repeated selection changed cached tint/rendering");}
        ThemeColors alternate=defaultThemeColors;alternate.heading={0,230,255,255};
        list.setThemeColors(alternate);checkWhiteLogo("megadrive");
        list.setThemeColors(defaultThemeColors);require(checkWhiteLogo("megadrive")==whiteMegaDrive,"Heading color must not tint the white system logo");
        list.setSystemNames(true);list.selectSystem("megadrive");const auto names=capture();
        require(names!=whiteMegaDrive,"System names option must replace logo artwork with menu text");
        list.setSystemNames(false);require(checkWhiteLogo("megadrive")==whiteMegaDrive,"Returning to system logos changed their appearance");
        checkWhiteLogo("gba");
        ShellView gbaShell;require(gbaShell.initialize(),"GBA preview shell failed");
        gbaShell.renderNavigation(renderer,640,480,Navigation::Section::Systems);
        gbaShell.renderFooter(renderer,640,480,ControlHints::Context::Systems);
        if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR"))
            require(IMG_SavePNG(surface,(std::filesystem::path(directory)/"console-gba.png").c_str())==0,"GBA preview save failed");
        gbaShell.shutdown();
        list.selectSystem("nes");list.setGameCount(3);const auto missingConsole=capture();
        require(capture()==missingConsole,"Missing console should be cached without visual errors");
        list.selectSystem("megadrive");list.setGameCount(2);const auto consoleAgain=capture();
        require(capture()==consoleAgain,"Console switching corrupted the retained preview");
        std::vector<Uint32> countPixels;
        for(const char* name:{"gb","gba","megadrive","psx","dreamcast"}) {
            systems.resize(1);systems[0].name=name;list.setSystems(&systems);list.setGameCount(2);
            const auto pixels=capture();std::vector<Uint32> region;
            // The contextual description now occupies the old fixed band and
            // deliberately changes by system. Compare only the neutral count
            // text below it, excluding accent captions and red illustration ink.
            int countInk=0;
            for(int y=350;y<430;++y)for(int x=330;x<590;++x){
                const auto pixel=pixels[y*640+x];const int r=(pixel>>16)&255,g=(pixel>>8)&255,b=pixel&255;
                const bool neutral=r>40 && r==g && b>=r && b-r<=8;
                region.push_back(neutral?pixel:0);countInk+=neutral;
            }
            require(countInk>20,"Games count fixture did not capture text");
            if(countPixels.empty())countPixels=region;
            else require(region==countPixels,"Games count moved when artwork aspect ratio changed");
        }
        // Real supplied artwork shapes, with the unchanged 640x480 layout.
        systems.resize(7);const char* catalogNames[]={"gb","gba","megadrive","psx","dreamcast","nes","arcade"};
        for(int i=0;i<7;++i){systems[i].name=catalogNames[i];systems[i].fullName=catalogNames[i];}
        list.setSystems(&systems);
        for(const char* name:{"gb","gba","megadrive","psx","dreamcast","arcade"}) {
            list.selectSystem(name);list.setGameCount(2);capture();
            ShellView shell;require(shell.initialize(),"Catalog preview shell failed");
            shell.renderNavigation(renderer,640,480,Navigation::Section::Systems);
            shell.renderFooter(renderer,640,480,ControlHints::Context::Systems);
            if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR"))
                require(IMG_SavePNG(surface,(std::filesystem::path(directory)/(std::string("sheet-")+name+".png")).c_str())==0,"Catalog screenshot failed");
            shell.shutdown();
        }
        // Identical labels/art aliases: both sides must still distinguish TATE.
        systems.resize(1);systems[0].fullName="Arcade";
        for(const auto base:{"arcade","fbneo"}){
            systems[0].name=base;list.setSystems(&systems);const auto normal=capture();
            systems[0].name=std::string(base)+"-tate";list.setSystems(&systems);const auto tate=capture();
            int left=0,right=0;
            for(int y=70;y<390;++y)for(int x=50;x<600;++x)if(normal[y*640+x]!=tate[y*640+x]){
                if(x<320)++left;else ++right;
            }
            require(left>10 && right>10,"TATE is indistinguishable in one artwork column");
        }
        for(const std::string section:{"activity","tools"}) {
            const std::vector<std::string> names=section=="activity"?
                std::vector<std::string>{"auto-lastplayed","imageviewer","auto-retroachievements","continue-playing"}:
                std::vector<std::string>{"settings","about","logs","scripts","file-manager","internet","diagnostics"};
            systems.resize(names.size());for(std::size_t i=0;i<names.size();++i){systems[i].name=names[i];systems[i].fullName=names[i];}
            list.configureConsoleArtwork(defaultThemeDirectory(),section);list.setSystems(&systems);
            for(const auto& name:names) {
                list.selectSystem(name);capture();
                ShellView shell;require(shell.initialize(),"Menu preview shell failed");
                shell.renderNavigation(renderer,640,480,section=="activity"?Navigation::Section::Activity:Navigation::Section::Tools);
                shell.renderFooter(renderer,640,480,section=="activity"?ControlHints::Context::Activity:ControlHints::Context::Tools);
                if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR"))
                    require(IMG_SavePNG(surface,(std::filesystem::path(directory)/(section+"-"+name+".png")).c_str())==0,"Menu artwork screenshot failed");
                shell.shutdown();
            }
        }
        list.shutdown(); list.shutdown();
        SDL_DestroyRenderer(renderer); SDL_FreeSurface(surface);
        IMG_Quit(); TTF_Quit(); SDL_Quit();
        std::cout << "System list caching, navigation, renderer replacement and shutdown passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n'; return 1;
    }
}
