#include "ui/ConsoleArtwork.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <vector>
#include <unistd.h>

static void require(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
int main(){
    namespace fs=std::filesystem;
    const auto root=fs::temp_directory_path()/("retrorun-console-art-"+std::to_string(getpid()));
    struct Cleanup{fs::path path;~Cleanup(){std::error_code error;fs::remove_all(path,error);}}cleanup{root};
    try{
        for(const SDL_Rect area:{SDL_Rect{10,20,240,260},SDL_Rect{0,0,100,80}}) {
            const auto plain=illustrationRect(area,{0,0,100,200},{0,0,100,200});
            const auto padded=illustrationRect(area,{100,50,100,200},{100,50,100,200});
            require(plain.x==padded.x && plain.y==padded.y && plain.w==padded.w && plain.h==padded.h,
                    "Transparent outer padding must not change optical layout");
            require(plain.x>=area.x && plain.y>=area.y && plain.x+plain.w<=area.x+area.w && plain.y+plain.h<=area.y+area.h,
                    "Normalized illustration escaped its common viewport");
        }
        const auto small=illustrationRect({0,0,240,260},{0,0,80,100},{0,0,80,100});
        require(small.w>150 && small.h>190,"Small illustration remained capped at source pixel size");
        const auto fringe=illustrationRect({0,0,240,260},{0,0,400,400},{160,150,80,100});
        require(fringe.w/5>150 && fringe.h/4>190,"Distant faint alpha shrank the actual illustration");
        SDL_setenv("SDL_VIDEODRIVER","dummy",1);require(SDL_Init(SDL_INIT_VIDEO)==0,"SDL initialization failed");
        require(IMG_Init(IMG_INIT_PNG)&IMG_INIT_PNG,"PNG initialization failed");
        auto* screen=SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888);
        auto* renderer=SDL_CreateSoftwareRenderer(screen);require(renderer,"Renderer failed");
        fs::create_directories(root/"systems/megadrive");
        auto config=[&](const char* attrs){std::ofstream out(root/"systems/console-artwork.xml");out<<"<consoleArtwork "<<attrs<<"><alias name='genesis' system='megadrive'/><description name='megadrive'>Sega classics</description></consoleArtwork>";};
        auto fixture=[&](int width,int height,const fs::path& path){
            auto* image=SDL_CreateRGBSurfaceWithFormat(0,width,height,32,SDL_PIXELFORMAT_RGBA32);require(image,"Fixture failed");
            SDL_FillRect(image,nullptr,0);
            const Uint32 red=SDL_MapRGBA(image->format,255,48,79,255);
            SDL_Rect edge{0,0,width,3};SDL_FillRect(image,&edge,red);edge.y=height-3;SDL_FillRect(image,&edge,red);
            edge={0,0,3,height};SDL_FillRect(image,&edge,red);edge.x=width-3;SDL_FillRect(image,&edge,red);
            require(IMG_SavePNG(image,path.c_str())==0,"Fixture save failed");SDL_FreeSurface(image);
        };
        const auto path=root/"systems/megadrive/console.png";fixture(400,200,path);
        ConsoleArtwork art;
        const SDL_Rect bounds{330,90,240,240};
        config("enabled='false'");art.configure(root);require(art.description("genesis")=="Sega classics","Description must use artwork aliases");require(art.description("unknown").empty(),"Unknown system must not invent a description");
        art.configure(root,"tools");require(art.description("genesis").empty(),"Descriptions leaked across sections");
        auto capture=[&](const char* id){SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);art.draw(renderer,id,bounds);std::vector<Uint32> pixels(640*480);require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,"Readback failed");return pixels;};
        const auto blank=capture("megadrive");require(!art.enabled(),"Preview must be opt-in");
        config("enabled='true' opacity='255'");art.configure(root);
        const auto landscape=capture("megadrive");require(landscape!=blank,"Artwork missing");
        require(capture("genesis")==landscape,"Theme alias changed artwork");
        // Transparent center must reveal the exact existing page background.
        require(landscape[210*640+450]==0xff121216,"Artwork background is opaque");
        for(int y=0;y<480;++y)for(int x=0;x<640;++x)
            if(x<bounds.x || x>=bounds.x+bounds.w || y<bounds.y || y>=bounds.y+bounds.h)
                require(landscape[y*640+x]==blank[y*640+x],"Artwork escaped preview bounds");
        fs::create_directories(root/"systems/gba");fixture(200,400,root/"systems/gba/console.png");
        const auto gbaCached=capture("gba");require(gbaCached!=blank,"Second available illustration failed");
        fs::remove(path);fs::remove(root/"systems/gba/console.png");
        for(int repeat=0;repeat<8;++repeat) {
            require(capture("megadrive")==landscape,"Switching reloaded an already cached console");
            require(capture("gba")==gbaCached,"Second cached illustration was lost");
        }
        art.clear();fixture(400,200,path);require(capture("megadrive")==landscape,"Reset fixture failed");
        fs::remove(path);require(capture("gba")==blank,"Missing artwork should leave no placeholder");
        require(capture("genesis")==landscape,"Returning from a miss must reuse the last good texture");
        fs::create_directories(root/"systems/gba");fixture(200,400,root/"systems/gba/console.png");
        require(capture("gba")==blank,"Miss should remain cached until invalidation");
        art.clear();const auto portrait=capture("gba");require(portrait!=blank && portrait!=landscape,"Portrait preview was not fitted");
        require(capture("../../megadrive")==blank,"Unsafe identifier accepted");
        config("enabled='false'");art.configure(root);require(!art.enabled() && capture("gba")==blank,"Disabled theme still draws preview");
        config("enabled='true' x='nan' width='100' opacity='999'");art.configure(root);
        const auto bounded=art.bounds(640,480,64,400,600);require(bounded.x>=0 && bounded.x+bounded.w<=600,"Invalid theme values escaped the viewport");
        {std::ofstream out(root/"systems/console-artwork.xml");out<<"broken XML";}
        art.configure(root);require(!art.enabled(),"Invalid theme should fall back to plain list");
        fs::create_directories(root/"tools/settings");fixture(200,200,root/"tools/settings/console.png");
        {std::ofstream out(root/"tools/console-artwork.xml");out<<"<consoleArtwork enabled='true'/>";}
        art.configure(root,"tools");require(art.enabled() && capture("settings")!=blank,"Tools namespace artwork failed");
        fs::create_directories(root/"tools/padded");
        auto* padded=SDL_CreateRGBSurfaceWithFormat(0,300,200,32,SDL_PIXELFORMAT_RGBA32);
        require(padded,"Padded optical fixture failed");SDL_FillRect(padded,nullptr,0);
        SDL_Rect drawing{30,50,80,80};SDL_FillRect(padded,&drawing,SDL_MapRGBA(padded->format,255,48,79,255));
        SDL_Rect faint{299,199,1,1};SDL_FillRect(padded,&faint,SDL_MapRGBA(padded->format,255,48,79,1));
        require(IMG_SavePNG(padded,(root/"tools/padded/console.png").c_str())==0,"Padded fixture save failed");SDL_FreeSurface(padded);
        const auto centered=capture("padded");int left=640,right=-1,top=480,bottom=-1;
        for(int y=0;y<480;++y)for(int x=0;x<640;++x) {
            const auto pixel=centered[y*640+x];if(((pixel>>16)&255)>100 && ((pixel>>8)&255)<100){left=std::min(left,x);right=std::max(right,x);top=std::min(top,y);bottom=std::max(bottom,y);}
        }
        require(right>=left && std::abs((left+right)/2-(bounds.x+bounds.w/2))<=1 && std::abs((top+bottom)/2-(bounds.y+bounds.h/2))<=1,
                "Transparent padding/faint outlier must not move the visible illustration off center");
        art.configure(root,"tools");const auto toolsStatic=capture("settings");
        art.setAnimationsEnabled(true);const auto firstAcquire=capture("settings");
        require(art.isAnimating() && firstAcquire!=toolsStatic,"Tools artwork did not acquire");
        fs::remove(root/"tools/settings/console.png"); // Animation must reuse cached pixels.
        art.updateAnimation(1000,false);require(capture("settings")==firstAcquire,"Hidden animation clock advanced");
        art.updateAnimation(1050,true);const auto nextAcquire=capture("settings");
        require(nextAcquire!=firstAcquire,"Visible delta did not animate cached artwork");
        art.updateAnimation(8000,false);require(capture("settings")==nextAcquire,"Covered artwork kept animating");
        art.updateAnimation(8050,true);require(capture("settings")!=toolsStatic,"Resume consumed the hidden wall time");
        art.setAnimationsEnabled(false);require(!art.isAnimating() && capture("settings")==toolsStatic,"OFF changed the static cached artwork");
        config("enabled='true' opacity='255'");fixture(400,200,path);
        art.setAnimationsEnabled(true);art.configure(root);require(capture("megadrive")!=blank,"Systems fixture missing");
        require(art.isAnimating(),"Systems console illustration did not acquire");
        const auto systemAcquire=capture("megadrive");
        art.updateAnimation(1000,false);art.updateAnimation(1050,true);
        require(capture("megadrive")!=systemAcquire,"Systems artwork did not advance");
        art.setAnimationsEnabled(false);require(capture("megadrive")==landscape,"Systems OFF must retain exact static artwork");
        // Exercise XML -> cached artwork -> profile rendering end to end.
        fixture(200,200,root/"tools/settings/console.png");
        auto playsDetail=[&](const char* profile){
            {std::ofstream out(root/"tools/console-artwork.xml");out<<"<consoleArtwork enabled='true'><animation name='settings' profile='"<<profile<<"'/></consoleArtwork>";}
            art.configure(root,"tools");art.setAnimationsEnabled(true);capture("settings");
            bool detail=false;
            art.setArtworkCue([&](ArtworkAnimator::Cue cue){detail|=cue==ArtworkAnimator::Cue::Detail;});
            art.updateAnimation(0,false);
            for(Uint32 tick=100;tick<=55000 && !detail;tick+=100)art.updateAnimation(tick,true);
            art.setArtworkCue({});
            return detail;
        };
        require(playsDetail("diagnostic") && !playsDetail("default"),"XML profile was not applied to the cached artwork");
        require(!playsDetail("unknown"),"Unknown XML profile must use generic rendering");
        art.configure(root,"activity");require(!art.enabled() && capture("settings")==blank,"Section configuration must clear previous cached artwork");
        art.configure(root,"../tools");require(!art.enabled(),"Unsafe section namespace accepted");
        // One-pixel horizontal details at different resampling phases must
        // survive the bounded decode. Draw at 1:1 afterwards to isolate that
        // stage from the final texture fit; nearest-neighbour lost whole rows.
        fs::create_directories(root/"systems/fine-lines");
#if SDL_VERSION_ATLEAST(2,0,16)
        // Linear surface scaling is provided by SDL 2.0.16+ (the ARM SDK and
        // macOS target). Legacy SDL retains the existing nearest fallback.
        const auto finePath=root/"systems/fine-lines/console.png";fixture(640,640,finePath);
        auto* fine=IMG_Load(finePath.c_str());require(fine,"Fine-line fixture missing");
        for(int i=0;i<8;++i){SDL_Rect row{4,42+47*i,632,1};SDL_FillRect(fine,&row,SDL_MapRGBA(fine->format,255,0,0,255));}
        require(IMG_SavePNG(fine,finePath.c_str())==0,"Fine-line fixture save failed");SDL_FreeSurface(fine);
        config("enabled='true' opacity='255'");art.configure(root);art.setAnimationsEnabled(false);
        SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);art.draw(renderer,"fine-lines",{0,0,640,640});
        std::vector<Uint32> finePixels(640*480);require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,finePixels.data(),640*4)==0,"Fine-line readback failed");
        int bands=0;bool previous=false;
        for(int y=0;y<450;++y){const auto pixel=finePixels[y*640+320];const bool red=((pixel>>16)&255)>30 && ((pixel>>8)&255)<25 && (pixel&255)<25;if(red&&!previous)++bands;previous=red;}
        require(bands==9,"Bounded decode dropped a fine contour");
#endif
        art.clear();SDL_DestroyRenderer(renderer);SDL_FreeSurface(screen);IMG_Quit();SDL_Quit();
        std::cout<<"Console artwork fit, alpha, alias, cache, misses and optional theme passed\n";
    }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
