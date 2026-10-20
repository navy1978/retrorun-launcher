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
        if(const char* preview=SDL_getenv("RETRORUN_PREVIEW_DIR"))SDL_SaveBMP(surface,(std::filesystem::path(preview)/"quick-info.bmp").c_str());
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
        menu.handle(Action::Back); require(!menu.isOpen(),"B did not exit Info");
        require(!readSystemInformation(".").empty(),"System information is empty");
        {
            namespace fs=std::filesystem;
            const auto root=fs::temp_directory_path()/("retrorun-folder-info-"+std::to_string(getpid()));
            fs::create_directories(root/"roms/Disc/tracks");
            struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{root};
            {std::ofstream(root/"roms/Disc/game.cue")<<"cue";std::ofstream(root/"roms/Disc/tracks/track.bin")<<std::string(1000,'x');}
            const auto folder=readGameFileInfo(root/"roms/Disc/game.cue",root/"roms");
            require(folder.bytes==3 && folder.folderBytes==1003 && !folder.folderPartial && folder.folder==root/"roms/Disc",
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
