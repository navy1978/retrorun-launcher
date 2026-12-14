#include "ui/InfoMenu.h"
#include "platform/SystemInfo.h"
#include <SDL_image.h>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <fstream>
#include <unistd.h>
#include "platform/GameFileInfo.h"
#include "ui/QuickOverlayLayout.h"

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
        for (const SDL_Point output:{SDL_Point{320,240},SDL_Point{640,480},SDL_Point{1280,720}}) {
            const QuickOverlayLayout layout(output.x,output.y);
            const auto c=layout.infoColumns(0);const auto row=layout.row(0);
            require(c.icon.x>=row.x && c.labelX>c.icon.x+c.icon.w &&
                c.labelX+c.labelWidth<c.valueRight-c.valueWidth && c.valueRight<=row.x+row.w,
                "Quick Info columns must reserve an icon gutter and separate aligned values at every size");
        }
        {
            const int originalMenu=UiStyle::menu;UiStyle::menu=18;
            auto* compactSurface=SDL_CreateRGBSurfaceWithFormat(0,480,320,32,SDL_PIXELFORMAT_ARGB8888);
            auto* compactRenderer=SDL_CreateSoftwareRenderer(compactSurface);require(compactRenderer!=nullptr,"Compact About renderer");
            {
                InfoMenu compact;compact.open();compact.handle(Action::Down);
                SDL_SetRenderDrawColor(compactRenderer,18,18,22,255);SDL_RenderClear(compactRenderer);compact.render(compactRenderer,480,320);
                const QuickOverlayLayout layout(480,320);const auto last=layout.row(1);Uint32 pixel=0;
                SDL_Rect sample{last.x+8,last.y+1,1,1};SDL_RenderReadPixels(compactRenderer,&sample,SDL_PIXELFORMAT_ARGB8888,&pixel,4);
                const auto fill=UiStyle::selectionFill(defaultThemeColors);
                require((pixel&0xffffff)==(Uint32(fill.r)<<16|Uint32(fill.g)<<8|fill.b),"About must position selected rows using shared compact geometry");
                if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR"))SDL_SaveBMP(compactSurface,(std::filesystem::path(directory)/"about-480.bmp").c_str());
            }
            SDL_DestroyRenderer(compactRenderer);SDL_FreeSurface(compactSurface);UiStyle::menu=originalMenu;
        }
        InfoMenu menu;
        auto capture=[&] {
            SDL_SetRenderDrawColor(renderer,18,18,22,255); SDL_RenderClear(renderer);
            menu.render(renderer,640,480);
            std::vector<Uint32> pixels(640*480);
            require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,"Readback failed");
            return pixels;
        };
        menu.open();menu.handle(Action::Accept);
        require(menu.page()==InfoMenu::Page::Info,"About must open Info");
        menu.handle(Action::Back);
        require(menu.page()==InfoMenu::Page::Menu,"B from Info must return to About");
        menu.handle(Action::Accept);
        require(menu.page()==InfoMenu::Page::Info,"About must preserve Info selection");
        menu.handle(Action::Back);menu.handle(Action::Down);menu.handle(Action::Accept);
        require(menu.page()==InfoMenu::Page::Credits,"About must open Credits");
        menu.handle(Action::Back);
        require(menu.page()==InfoMenu::Page::Menu,"B from Credits must return to About");
        menu.handle(Action::Accept);
        require(menu.page()==InfoMenu::Page::Credits,"About must preserve Credits selection");
        menu.handle(Action::Back);menu.handle(Action::Back);
        require(!menu.isOpen(),"B from About must close About");
        menu.openQuickInfo();
        require(menu.page()==InfoMenu::Page::QuickInfo && !menu.isScrolling(),"SELECT must open static Quick Info directly");
        const auto status=readQuickInfoStatus();menu.setQuickStatus(status);
        require(!status.localTime.empty() && !status.localDate.empty(),"Native clock information missing");
        const auto quick=capture();
        if(const char* preview=SDL_getenv("RETRORUN_PREVIEW_DIR"))SDL_SaveBMP(surface,(std::filesystem::path(preview)/"quick-info.bmp").c_str());
        for (int row=0;row<4;++row) {
            int visible=0;
            const auto icon=QuickOverlayLayout(640,480).infoColumns(row).icon;
            for (int y=icon.y;y<icon.y+icon.h;++y) for (int x=icon.x;x<icon.x+icon.w;++x) {
                const auto pixel=quick[y*640+x];
                if (((pixel>>16)&255)>200 && ((pixel>>8)&255)>200 && (pixel&255)>200) ++visible;
            }
            require(visible>20,"Each Quick Info row must show its own visible icon");
        }
        menu.handle(Action::Accept);
        require(menu.page()==InfoMenu::Page::QuickInfo,"Quick Info must remain read-only with only four status rows");
        require(quick==capture(),"Read-only Quick Info changed after Accept");
        menu.handle(Action::Up); menu.handle(Action::Down);
        require(quick==capture(),"Quick Info must not acquire a selection cursor");
        menu.handle(Action::Back);
        require(!menu.isOpen(),"B must close Quick Info and stop sampling");
        QuickInfoStatus fixture;fixture.localTime="20:14";fixture.localDate="20/10/2026";fixture.ipAddress="192.168.0.103";
        const auto barPixels=[&](Uint32 color) {
            const QuickOverlayLayout layout(640,480);const auto c=layout.infoColumns(3);const auto row=layout.row(3);
            int count=0;const auto* pixels=static_cast<Uint32*>(surface->pixels);
            const auto border=defaultThemeColors.label;
            const Uint32 borderPixel=0xff000000u|(Uint32(border.r)<<16)|(Uint32(border.g)<<8)|border.b;
            const int barHeight=std::max(6,std::min(12,row.h/2)),top=row.y+(row.h-barHeight)/2;
            int left=-1;
            for(int x=c.valueRight-c.valueWidth;x+48<c.valueRight;++x){
                bool line=true;for(int dx=0;dx<48;++dx)line &= pixels[top*surface->pitch/4+x+dx]==borderPixel;
                if(line){left=x;break;}
            }
            if(left>=0)for(int y=top+1;y<top+barHeight-1;++y)for(int x=left+1;x<left+47;++x)
                count+=pixels[y*surface->pitch/4+x]==color;
            return count;
        };
        for(const int percent:{100,50,21,20,10,5,0,-1}) {
            fixture.batteryPercent=percent;fixture.charging=false;menu.openQuickInfo();menu.setQuickStatus(fixture);capture();
            const int gold=barPixels(0xffffcd40u),red=barPixels(0xffe6001eu);
            if(percent>20)require(gold>0 && red==0,"Normal battery fill must use existing gold");
            if(percent>0 && percent<=20)require(red>0 && gold==0,"Critical battery fill must be red");
            if(percent<=0)require(gold==0 && red==0,"Empty/unavailable battery must not invent a fill");
            if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR"))SDL_SaveBMP(surface,(std::filesystem::path(directory)/("quick-info-battery-"+std::to_string(percent)+".bmp")).c_str());
        }
        fixture.batteryPercent=5;fixture.charging=true;menu.openQuickInfo();menu.setQuickStatus(fixture);capture();
        require(barPixels(0xffe6001eu)>0 && barPixels(0xffffcd40u)==0,"Low charge must stay red until above 20%, including while charging");
        if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR"))SDL_SaveBMP(surface,(std::filesystem::path(directory)/"quick-info-charging.bmp").c_str());
        fixture.ipAddress="2001:db8:1234:5678:90ab:cdef:1234:5678";menu.openQuickInfo();menu.setQuickStatus(fixture);capture();
        fixture.ipAddress.clear();fixture.batteryPercent=-1;fixture.charging=false;menu.openQuickInfo();menu.setQuickStatus(fixture);capture();
        if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR"))SDL_SaveBMP(surface,(std::filesystem::path(directory)/"quick-info-unavailable.bmp").c_str());
        ThemeColors quickPalette;quickPalette.active={40,210,120,255};quickPalette.panel={28,20,36,255};
        const auto originalQuick=capture();menu.setThemeColors(quickPalette);
        require(capture()!=originalQuick,"Quick Info must refresh when only semantic accent/panel colors change");
        menu.setThemeColors(defaultThemeColors);require(capture()==originalQuick,"Quick Info theme restoration must be stable");
        for(const auto size:{SDL_Point{320,240},SDL_Point{1280,720},SDL_Point{640,480}}) {
            menu.clearTextures();SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);
            surface=SDL_CreateRGBSurfaceWithFormat(0,size.x,size.y,32,SDL_PIXELFORMAT_ARGB8888);
            require(surface!=nullptr,"Quick Info resize surface failed");renderer=SDL_CreateSoftwareRenderer(surface);
            require(renderer!=nullptr,"Quick Info resize renderer failed");
            SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);menu.render(renderer,size.x,size.y);
            const QuickOverlayLayout layout(size.x,size.y);const auto last=layout.row(3);
            require(layout.left>=0 && layout.left+layout.width<=size.x && last.y+last.h+8<size.y,"Quick Info panel must fit at every tested resolution");
            if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR"))SDL_SaveBMP(surface,(std::filesystem::path(directory)/("quick-info-"+std::to_string(size.x)+".bmp")).c_str());
        }
        menu.handle(Action::Back);
        SystemInfoService info;menu.setInformation(info.information("."));
        menu.open(); menu.handle(Action::Accept);
        require(menu.page()==InfoMenu::Page::Info && !menu.isScrolling(),"Info page must remain static");
        const auto defaultInfo=capture();
        ThemeColors custom;custom.label={0,220,100,255};custom.text={80,130,255,255};
        menu.setThemeColors(custom);const auto themedInfo=capture();
        require(themedInfo!=defaultInfo && menu.page()==InfoMenu::Page::Info,"Palette change did not refresh the open Info screen");
        bool labelTint=false,valueTint=false;
        for(int y=120;y<408;++y)for(int x=20;x<620;++x){const auto pixel=themedInfo[y*640+x];
            labelTint|=x<260 && ((pixel>>8)&255)>160 && ((pixel>>16)&255)<40;
            valueTint|=x>280 && (pixel&255)>180 && ((pixel>>16)&255)<110;
        }
        require(labelTint && valueTint,"Info labels and values must use separate palette colors");
        menu.setThemeColors(defaultThemeColors);require(capture()==defaultInfo,"Restoring palette changed cached Info content");
        SystemInformation longInformation{{{"Long label for horizontal scrolling","A very long system version string which must remain on one line rather than wrapping"},{"OS","Short"}}, {{"RAM",1024*1024,512*1024,512*1024,false,CapacityKind::Memory}}};
        menu.setInformation(longInformation);
        TextMotion::beginFrame();const auto longInfo=capture();
        require(TextMotion::pending,"Long Info values must schedule horizontal scrolling");
        // Native 24px menu glyphs occupy one row, never spill into the next row's gap.
        for(int y=151;y<156;++y)for(int x=20;x<610;++x)
            require(longInfo[y*640+x]==longInfo[151*640+20],"Info rows must not wrap into the spacing between rows");
        SDL_Delay(1850);require(capture()!=longInfo,"Long Info labels and values did not scroll horizontally");
        longInformation.capacities[0].used=600*1024;longInformation.capacities[0].available=424*1024;
        require(menu.setInformation(longInformation),"Capacity refresh was ignored");const auto refreshed=capture();
        bool continued=false;for(int y=120;y<150;++y)for(int x=20;x<620;++x)continued|=refreshed[y*640+x]!=longInfo[y*640+x];
        require(continued,"Capacity refresh must not reset static labels/values to the start of their marquee");
        if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR"))SDL_SaveBMP(surface,(std::filesystem::path(directory)/"system-info-single-line.bmp").c_str());
        menu.setInformation({{},{{"RAM",1024ull*1024*1024,512ull*1024*1024,512ull*1024*1024,false,CapacityKind::Memory},{"/storage/roms",64ull*1024*1024*1024,16ull*1024*1024*1024,48ull*1024*1024*1024,false}}});
        capture();
        const auto* capacityPixels=static_cast<Uint32*>(surface->pixels);
        int filled=0,frame=0;
        const auto border=defaultThemeColors.label;
        const Uint32 borderPixel=0xff000000u|(Uint32(border.r)<<16)|(Uint32(border.g)<<8)|border.b;
        for(int x=20;x<620;++x){
            frame+=capacityPixels[230*surface->pitch/4+x]==borderPixel;
            filled+=capacityPixels[232*surface->pitch/4+x]==0xffffcd40u;
        }
        require(frame>500 && filled>200 && filled<400,"RAM must use the Quick Info frame and the correct themed fill");
        if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR"))SDL_SaveBMP(surface,(std::filesystem::path(directory)/"system-info-capacity.bmp").c_str());
        SystemInformation overflowInfo;
        for(int i=0;i<30;++i)overflowInfo.fields.push_back({"Field "+std::to_string(i),"Value"});
        menu.setInformation(overflowInfo);const auto overflowTop=capture();
        const auto thumbPixel=overflowTop[121*640+619];
        require(thumbPixel!=overflowTop[407*640+619] && (thumbPixel&0xffffff)!=0x919196,"Overflowing Info must show a scrollbar at the top");
        for(int i=0;i<100;++i)menu.handle(Action::Down);const auto overflowBottom=capture();
        require(overflowBottom[407*640+619]==thumbPixel && overflowBottom[121*640+619]!=thumbPixel,"Info scrollbar must reach the bottom as content scrolls");
        menu.handle(Action::Back); require(menu.page()==InfoMenu::Page::Menu,"B did not return from Info to About");
        require(!readSystemInformation(".").empty(),"System information is empty");
        {
            namespace fs=std::filesystem;
            const auto root=fs::temp_directory_path()/("retrorun-folder-info-"+std::to_string(getpid()));
            fs::create_directories(root/"roms/Disc/tracks");
            struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{root};
            {std::ofstream(root/"roms/Disc/game.cue")<<"cue";std::ofstream(root/"roms/Disc/tracks/track.bin")<<std::string(1000,'x');}
            const auto folder=readGameFileInfo(root/"roms/Disc/game.cue",root/"roms");
            require(folder.bytes==3 && folder.folderBytes==1003 && !folder.folderPartial && folder.folder==fs::canonical(root/"roms/Disc"),
                "Nested CUE details must include its whole game folder and track sizes");
            require(readGameFileInfo(root/"roms/game.cue",root/"roms").folder.empty(),"Never total the entire ROM root");
            require(readGameFileInfo(root/"roms/Disc/game.cue",root/"other").folder.empty(),"Unknown ROM root must not trigger a folder scan");
            fs::create_symlink(root/"roms/Disc/tracks/track.bin",root/"roms/Disc/link.bin");
            fs::create_directory_symlink(root/"roms",root/"roms/Disc/loop");
            const auto linked=readGameFileInfo(root/"roms/Disc/game.cue",root/"roms");
            require(linked.folderBytes==1003 && linked.folderPartial,"Folder totals must exclude symlinks without following cycles");
        }
        Game game;game.name="Metadata fixture";game.path=(std::filesystem::temp_directory_path()/("retrorun-details-"+std::to_string(getpid())+".chd")).string();
        {std::ofstream file(game.path);file<<std::string(1024,'x');}
        const auto file=readGameFileInfo(game.path);
        require(file.bytes==1024 && file.format=="CHD" && file.allocatedBytes.has_value(),"Game file information missing or incorrect");
        std::filesystem::remove(game.path);
        require(!readGameFileInfo(game.path).bytes,"Missing file must not invent size");
        game.publisher="Fixture Publisher";game.players="1-2";game.rating=0.9f;game.playCount=17;
        game.description=std::string(4000,'x');int artworkCalls=0;
        menu.openGame(game,"Game Boy",true,[&](SDL_Renderer*)->SDL_Texture*{++artworkCalls;return nullptr;});
        require(menu.page()==InfoMenu::Page::GameInfo && !menu.isScrolling(),"Game details must remain event-driven");
        const auto details=capture();menu.handle(Action::Down);require(details!=capture(),"Metadata did not scroll");
        menu.handle(Action::Accept);require(menu.expandedArtwork() && menu.page()==InfoMenu::Page::GameInfo,"Artwork did not expand");capture();
        menu.handle(Action::Back);require(!menu.expandedArtwork() && menu.isOpen(),"B from expanded artwork must preserve details");
        menu.handle(Action::Back);require(!menu.isOpen() && artworkCalls>=3,"B did not return to underlying selection");
        menu.open(); menu.handle(Action::Down); menu.handle(Action::Accept);
        require(menu.page()==InfoMenu::Page::Credits && menu.isScrolling(),"Credits did not start scrolling");
        const auto first=capture();
        for (int y=120;y<408;++y) for (int x=20;x<620;++x)
            require(first[y*640+x]==first[120*640+20],"Credits must start below the visible viewport");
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
        capture(); menu.handle(Action::Back); require(menu.page()==InfoMenu::Page::Menu,"B did not return from Credits to About");
        menu.open(); menu.handle(Action::Down); menu.handle(Action::Accept);
        require(!menu.fastScrolling(),"New credits visit retained fast speed");
        capture(); menu.shutdown(); menu.shutdown();
        SDL_DestroyRenderer(renderer); SDL_FreeSurface(surface); IMG_Quit(); TTF_Quit(); SDL_Quit();
        std::cout << "Info, credits scrolling/speed, input and resource lifetime passed\n";
    } catch (const std::exception& error) { std::cerr<<error.what()<<'\n'; return 1; }
}
