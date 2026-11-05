#include "ui/LogMenu.h"
#include "ui/TextWrap.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>

namespace fs=std::filesystem;
void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(){
    const auto root=fs::temp_directory_path()/("retrorun-log-menu-"+std::to_string(getpid()));
    fs::create_directories(root);struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{root};
    try{
        SDL_setenv("SDL_VIDEODRIVER","dummy",1);require(SDL_Init(SDL_INIT_VIDEO)==0 && TTF_Init()==0,"SDL init failed");
        const auto cfg=root/"retrorun.cfg";{std::ofstream f(cfg);f<<"retrorun_log_level=ERROR\n";}
        {std::ofstream f(root/"retrorun.log");for(int i=0;i<500;++i)f<<i<<": "<<std::string(180,'x')<<" UTF-8 àè日本語\n";f<<"[WARNING] Sample warning; body stays neutral\n[ERROR] Sample error; body stays neutral\n";}
        using A=LogMenu::Action;LogMenu menu;menu.open(cfg);
        menu.handle(A::Down);menu.handle(A::Down);
        require(menu.handle(A::Accept)==LogMenu::Result::Saved && RetroRunDiagnostics::load(cfg).level=="DEBUG","Menu did not save FE debug setting");
        menu.handle(A::Down);require(menu.handle(A::Accept)==LogMenu::Result::Saved && RetroRunDiagnostics::load(cfg).fileLogging,"Menu did not enable native FE file logging");
        menu.handle(A::Up);menu.handle(A::Up);menu.handle(A::Accept);require(menu.isViewer(),"Last game log view unavailable");
        for(const SDL_Point size:{SDL_Point{320,240},SDL_Point{640,480},SDL_Point{1280,720}}){
            auto* surface=SDL_CreateRGBSurfaceWithFormat(0,size.x,size.y,32,SDL_PIXELFORMAT_ARGB8888);require(surface,"Surface unavailable");
            auto* renderer=SDL_CreateSoftwareRenderer(surface);require(renderer,"Renderer unavailable");
            SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);
            menu.render(renderer,size.x,size.y);
            if(const char* preview=SDL_getenv("RETRORUN_PREVIEW_DIR");preview && size.x==640)SDL_SaveBMP(surface,(fs::path(preview)/"log-viewer.bmp").c_str());
            if(size.x==640){
                auto pixels=[&]{std::vector<Uint32> data(size.x*size.y);require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,data.data(),size.x*4)==0,"Log readback failed");return data;};
                const auto latest=pixels();menu.handle(A::Down);SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);menu.render(renderer,size.x,size.y);
                require(pixels()==latest,"Opening a log must start at the newest visible lines");
                menu.handle(A::Up);SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);menu.render(renderer,size.x,size.y);
                require(pixels()!=latest,"Log Up must reveal previous lines from its initial tail view");
                const auto oneLine=pixels();menu.handle(A::PageUp);menu.render(renderer,size.x,size.y);
                require(pixels()!=oneLine,"Page Up must advance by a viewport instead of one line");
                menu.setPageTriggers(true,false,1000);menu.render(renderer,size.x,size.y);const auto pressed=pixels();
                require(!menu.updatePaging(1349) && menu.updatePaging(1350),"Held trigger initial delay failed");
                menu.render(renderer,size.x,size.y);require(pixels()!=pressed,"Held L2 did not keep paging");
                require(!menu.updatePaging(1469) && menu.updatePaging(1470),"Held trigger repeat interval failed");
                menu.setPageTriggers(false,false,1480);require(!menu.updatePaging(5000),"Released trigger kept paging");
                menu.setPageTriggers(true,true,5000);require(!menu.updatePaging(6000),"Opposing triggers must be neutral");
                menu.handle(A::Accept);menu.render(renderer,size.x,size.y);
            }
            for(int i=0;i<30;++i)menu.handle(A::Down);menu.render(renderer,size.x,size.y);
            menu.handle(A::Left);menu.render(renderer,size.x,size.y);menu.handle(A::Right);menu.render(renderer,size.x,size.y);
            menu.handle(A::Accept);menu.render(renderer,size.x,size.y);
            if(const char* preview=SDL_getenv("RETRORUN_PREVIEW_DIR");preview && size.x==640){
                menu.handle(A::Back);SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);menu.render(renderer,size.x,size.y);
                SDL_SaveBMP(surface,(fs::path(preview)/"logs-menu.bmp").c_str());menu.handle(A::Accept);
            }
            menu.clearTextures();SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);
        }
        menu.handle(A::Back);require(menu.isOpen() && !menu.isViewer(),"Back must return to Logs menu");
        menu.handle(A::Back);require(!menu.isOpen(),"Second Back must return to Tools");
        menu.open({});menu.handle(A::Accept);require(menu.isViewer(),"System log must be available independently of runtime configuration");menu.handle(A::Back);
        menu.handle(A::Down);menu.handle(A::Down);require(menu.handle(A::Accept)==LogMenu::Result::Failed,"Missing runtime config must not be fabricated");
        TTF_Font* font=nullptr;
        for(const char* path:{"/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf","/usr/share/fonts/liberation/LiberationSans-Regular.ttf","/System/Library/Fonts/Supplemental/Arial.ttf"})if(fs::exists(path)){font=TTF_OpenFont(path,16);break;}
        require(font,"Wrap test font unavailable");
        require(logSeverity("[INFO] message contains [ERROR]").length==0,"Body text was treated as a severity label");
        require(logSeverity("prefix [WARN] message").length==6 && !logSeverity("prefix [WARNING] message").error,"Warning level recognition failed");
        require(logSeverity("prefix [ERROR] message").error,"Error level recognition failed");
        auto* levelSurface=SDL_CreateRGBSurfaceWithFormat(0,640,100,32,SDL_PIXELFORMAT_ARGB8888);auto* levelRenderer=SDL_CreateSoftwareRenderer(levelSurface);
        LogLine line;const auto normal=SDL_Color{235,235,240,255};
        for(const auto item:{std::pair<const char*,bool>{"prefix [WARNING] suffix",false},{"prefix [ERROR] suffix",true}}){
            SDL_SetRenderDrawColor(levelRenderer,0,0,0,255);SDL_RenderClear(levelRenderer);line.draw(levelRenderer,font,item.first,10,50,30,normal);
            int left=0,h=0,right=0;TTF_SizeUTF8(font,"prefix ",&left,&h);TTF_SizeUTF8(font,item.second?"[ERROR]":"[WARNING]",&right,&h);
            bool colored=false;auto* pixels=static_cast<Uint32*>(levelSurface->pixels);
            for(int y=0;y<100;++y)for(int x=0;x<640;++x){Uint8 r,g,b,a;SDL_GetRGBA(pixels[y*(levelSurface->pitch/4)+x],levelSurface->format,&r,&g,&b,&a);const bool tint=item.second?(r>g+30 && r>b+30):(r>b+30 && g>b+30);if(tint){require(x>=10+left && x<10+left+right,"Severity color escaped level token");colored=true;}}
            require(colored,"Severity token was not tinted");
        }
        if(const auto* preview=SDL_getenv("RETRORUN_LOG_COLORS_PREVIEW"))SDL_SaveBMP(levelSurface,preview);
        line.clear();SDL_DestroyRenderer(levelRenderer);SDL_FreeSurface(levelSurface);
        std::string sample=std::string(800,'x')+" àè日本語 "+std::string(800,'y');
        const auto lines=wrapTextLines(font,sample,180);std::string joined;
        for(const auto& line:lines){int w=0,h=0;require(TTF_SizeUTF8(font,line.c_str(),&w,&h)==0 && w<=180,"Unbroken log/file token escaped its viewport");joined+=line;}
        require(joined==sample,"Text wrapping lost UTF-8 content");TTF_CloseFont(font);
        menu.shutdown();menu.shutdown();TTF_Quit();SDL_Quit();
        std::cout<<"Logs navigation/settings, paging, UTF-8 wrapping, resizing and lifecycle passed\n";
    }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
