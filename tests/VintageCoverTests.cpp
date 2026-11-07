#include "artwork/VintageCoverAssets.h"
#include "ui/GameListView.h"
#include "config/GamelistParser.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <thread>
#include <chrono>
#include <set>
#include <unistd.h>
namespace fs=std::filesystem;
static void require(bool v,const char* m){if(!v)throw std::runtime_error(m);}
static std::string pixels(const vintage::Surface& s){return s?std::string(static_cast<char*>(s->pixels),s->pitch*s->h):std::string{};}
static vintage::Result wait(vintage::Worker& w,std::uint64_t ticket){
    vintage::Result r;for(int i=0;i<300;++i){if(w.take(ticket,r))return r;std::this_thread::sleep_for(std::chrono::milliseconds(10));}throw std::runtime_error("worker timeout");
}
int main(int argc,char** argv){
 try{
    require(argc>=3,"source and output required");fs::path source=argv[1],out=argv[2];fs::create_directories(out);
    SDL_setenv("XDG_CACHE_HOME",(out/("xdg-"+std::to_string(getpid()))).c_str(),1);
    SDL_setenv("SDL_VIDEODRIVER","dummy",1);require(!SDL_Init(SDL_INIT_VIDEO) && !TTF_Init(),"media init");IMG_Init(IMG_INIT_PNG);
    vintage::Request r;r.system="gb";r.systemName="Game Boy";r.title="Tetris (Europe)";r.root="roms/gb";r.relative="Tetris.gb";
    r.resources=source/"resources/themes/default/no-cover";r.font=r.resources/"font.ttf";r.logo=source/"resources/themes/default/icons/systems/gb.png";r.cache=out/"cache";
    if(argc>3 && std::string(argv[3])=="--vector"){
        auto result=vintage::compose(r);const auto st=vintage::style(r);
        std::cout<<vintage::digest("")<<' '<<vintage::digest("a")<<' '<<result.key<<' '<<st.sticker<<' '<<vintage::digest(pixels(result.surface))<<'\n';return 0;
    }
    require(vintage::digest("")=="cbf29ce484222325" && vintage::digest("a")=="af63dc4c8601ec8c","FNV fixed vectors");
    require(vintage::fields({"a:b","c"})!=vintage::fields({"a","b:c"}),"ambiguous fields");
    require(vintage::normalize("  TETRIS\tÉ  ")=="tetris É","locale-independent normalization");
    require(vintage::title("","/roms/Game (USA) [Rev 2].zip","Unknown")=="Game (USA) [Rev 2]","filename identity damaged");
    auto first=vintage::compose(r);require(first.surface && first.generated && fs::exists(first.png),"cold PNG composition");
    auto warm=vintage::compose(r);require(pixels(first.surface)==pixels(warm.surface),"cache changed pixels");
    auto clone=r;clone.relative="folder/Tetris.gb";require(vintage::key(clone)!=first.key,"record identities collide");require(vintage::style(clone).sticker==vintage::style(r).sticker,"record path changed style");
    clone=r;clone.root="sd2/gb";require(vintage::key(clone)!=first.key,"root identities collide");
    clone=r;clone.system="nes";require(vintage::key(clone)!=first.key,"systems collide");
    clone=r;clone.title+=" Revised";require(vintage::key(clone)!=first.key,"title invalidation");
    clone=r;clone.width=256;require(vintage::key(clone)!=first.key,"size invalidation");
    clone=r;clone.logo.clear();require(vintage::key(clone)!=first.key,"logo invalidation");
    clone=r;++clone.generatorVersion;require(vintage::key(clone)!=first.key,"generator version invalidation");
    clone=r;clone.font=out/"changed-font.ttf";fs::copy_file(r.font,clone.font,fs::copy_options::overwrite_existing);require(vintage::key(clone)==first.key,"resource path alone changed pixels/key");
    {std::ofstream font(clone.font,std::ios::app);font<<"digest-change";}require(vintage::key(clone)!=first.key,"font content invalidation");
    clone=r;clone.resources=out/"changed-theme";fs::create_directories(clone.resources);fs::copy_file(r.resources/"manifest.json",clone.resources/"manifest.json",fs::copy_options::overwrite_existing);
    {std::ofstream manifest(clone.resources/"manifest.json",std::ios::app);manifest<<"changed resources";}require(vintage::key(clone)!=first.key,"theme dependency invalidation");
    {std::ofstream f(first.png);f<<"corrupt";}auto repaired=vintage::compose(r);require(pixels(repaired.surface)==pixels(first.surface),"corrupt cache recovery");
    clone=r;clone.cache=out/"not-directory";{std::ofstream f(clone.cache);f<<"x";}require(bool(vintage::compose(clone).surface),"unwritable cache lost in-memory fallback");
    clone=r;clone.original=(out/("original-"+std::to_string(getpid())+".png")).string();require(vintage::compose(clone).originalState==vintage::Result::OriginalState::Missing,"missing original state");
    {std::ofstream f(clone.original);f<<"broken";}require(vintage::compose(clone).originalState==vintage::Result::OriginalState::Corrupt,"corrupt original state");
    require(!IMG_SavePNG(first.surface.get(),clone.original.c_str()),"original fixture");auto original=vintage::compose(clone);require(!original.generated && original.originalState==vintage::Result::OriginalState::Valid,"original priority");
    auto xml=out/"gamelist.xml";{std::ofstream f(xml);f<<"<gameList><game><path>g.gb</path><name>Real name</name><retrorunScrape state='partial' cover='generated'/></game></gameList>";}
    auto parsed=GamelistParser().parse(xml);require(parsed.size()==1 && parsed.begin()->second.metadataState==MetadataState::Partial && parsed.begin()->second.artworkOrigin==ArtworkOrigin::Generated && parsed.begin()->second.image.empty(),"synthetic changed metadata state");
    // A persisted PNG must bypass even a deliberately huge generation delay.
    {vintage::Worker reader;auto start=std::chrono::steady_clock::now();auto ready=wait(reader,reader.request(r,5000));require(ready.surface && !ready.composed && std::chrono::steady_clock::now()-start<std::chrono::seconds(1),"disk cache inherited generation debounce");
     std::this_thread::sleep_for(std::chrono::milliseconds(2100));auto hot=reader.request(r,5000);vintage::Result immediate;require(reader.take(hot,immediate),"warm RAM cover was deferred after two seconds");
     clone=r;clone.title="Not generated by a cache lookup";const auto renders=reader.statistics().renders;const auto cold=reader.request(clone,5000);
     for(int tick=0;tick<200 && reader.lookupPending(cold);++tick)std::this_thread::sleep_for(std::chrono::milliseconds(2));
     require(!reader.lookupPending(cold) && !reader.take(cold,immediate) && reader.statistics().renders==renders,"cache probe composed or delayed a true miss");reader.invalidate();reader.stop();}
    vintage::Worker worker;auto ticket=worker.request(r,200);ticket=worker.request(r,200);auto result=wait(worker,ticket);require(result.surface && worker.statistics().jobs==1,"pending dedup/backpressure");
    auto held=result.surface;for(int i=0;i<16;++i){clone=r;clone.title="Cache entry "+std::to_string(i);clone.width=512;clone.height=512;wait(worker,worker.request(clone,0));}
    require(worker.statistics().bytes<=8*1024*1024 && pixels(held)==pixels(first.surface),"LRU ownership/budget");
    for(int i=0;i<100;++i){clone=r;clone.title="Fast scroll "+std::to_string(i);ticket=worker.request(clone,200);}
    auto last=wait(worker,ticket);require(last.surface && worker.statistics().queued==0,"latest selection completion");
    require(worker.statistics().renders<25,"fast navigation flooded compositor");
    const auto before=worker.statistics().renders;clone=r;clone.title="Cancelled generation";ticket=worker.request(clone,1000);worker.invalidate();std::this_thread::sleep_for(std::chrono::milliseconds(50));require(worker.statistics().renders==before,"invalidated request generated artwork");
    clone=r;clone.original=(out/("late-"+std::to_string(getpid())+".png")).string();ticket=worker.request(clone,0);require(wait(worker,ticket).generated,"missing original fallback");
    require(!IMG_SavePNG(first.surface.get(),clone.original.c_str()),"late original fixture");worker.invalidate();result=wait(worker,worker.request(clone,0));require(!result.generated,"negative cache survived original arrival/invalidation");
    worker.stop();
    std::set<unsigned> variants;unsigned candidate=0;auto screen=vintage::own(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_RGBA32));auto* renderer=SDL_CreateSoftwareRenderer(screen.get());require(renderer,"preview renderer");
    configureThemeAssets({source/"resources/themes/default"});
    for(unsigned variant=1;variant<=12;++variant){
        auto cover=r;
        cover.system=variant%3==1?"psx":variant%3==2?"snes":"gb";
        cover.systemName=variant%3==1?"PlayStation":variant%3==2?"Super Nintendo":"Game Boy";
        cover.logo=source/("resources/themes/default/icons/systems/"+cover.system+".png");
        if(variant==12){cover.system="missing-logo";cover.systemName="Unknown system";cover.logo.clear();}
        do{cover.title="Vintage game "+std::to_string(candidate++);}while(vintage::style(cover).sticker!=variant);
        variants.insert(variant);
        {char name[32];std::snprintf(name,sizeof(name),"no-cover-%02u.png",variant);auto sticker=vintage::own(readFileImage(r.resources/name));require(bool(sticker),"sticker decode");auto rgba=vintage::own(SDL_ConvertSurfaceFormat(sticker.get(),SDL_PIXELFORMAT_RGBA32,0));bool transparent=false,solid=false;for(int y=0;y<rgba->h;++y)for(int x=0;x<rgba->w;++x){auto alpha=static_cast<Uint8*>(rgba->pixels)[y*rgba->pitch+x*4+3];transparent|=alpha==0;solid|=alpha>=128;}require(transparent && solid && rgba->w<=512 && rgba->h<=384,"sticker alpha/derivative bounds");}
        if(variant%3==1){cover.width=256;cover.height=384;}else if(variant%3==2){cover.width=384;cover.height=256;}
        if(variant==12){do{cover.title="L’avventura più lunga — 日本語 (Europe) [Rev 2] e un titolo molto lungo "+std::to_string(candidate++);}while(vintage::style(cover).sticker!=variant);cover.logo.clear();}
        auto rendered=vintage::render(cover);require(bool(rendered),"asset renderer failed");
        for(int y=0;y<rendered->h;++y)for(int x=0;x<rendered->w;++x)require(static_cast<Uint8*>(rendered->pixels)[y*rendered->pitch+x*4+3]==255,"generated cover not opaque");
        require(!IMG_SavePNG(rendered.get(),(out/("cover-"+std::to_string(variant)+".png")).c_str()),"preview save");
        // Exercise actual shared GameListView in Systems / Favorites / Activity.
        std::vector<Uint32> sharedPixels;
        for(int mode=0;mode<3;++mode){
            Game game;game.systemId=cover.system;game.systemTitle=cover.systemName;game.logicalRoot="roms/"+game.systemId;game.relativePath="preview-"+std::to_string(variant)+".gb";game.path="/roms/gb/"+game.relativePath;game.name=cover.title;if(variant==12){game.systemId="missing-logo";game.systemTitle="Unknown system";}
            Game reference=game;reference.path="/reference.gb";reference.image=(out/("cover-"+std::to_string(variant)+".png")).string();
            System system;system.name=mode==0?"gb":mode==1?"favorites":"activity";system.fullName=cover.systemName;
            GameListView view;require(view.initialize(),"view fonts");if(mode)view.setCollectionMode();view.setArtworkSystemResolver([](std::size_t){return std::string_view("gb");});view.setCoverStyle(variant%2?CoverStyle::Flat:CoverStyle::Case);view.setContent(&system,mode==0?std::vector<Game>{game,reference}:std::vector<Game>{game});
            for(int tick=0;tick<300 && !view.syntheticArtwork();++tick){view.updateArtwork(renderer,SDL_GetTicks());std::this_thread::sleep_for(std::chrono::milliseconds(10));}
            require(view.syntheticArtwork(),"shared view fallback missing");
            auto* texture=view.selectedArtwork(renderer);int tw=0,th=0;SDL_QueryTexture(texture,nullptr,nullptr,&tw,&th);require(tw>0 && th>0,"synthetic texture dimensions");
            SDL_Rect raw{0,0,tw,th};SDL_RenderCopy(renderer,texture,nullptr,&raw);std::vector<Uint32> actual(tw*th);require(!SDL_RenderReadPixels(renderer,&raw,SDL_PIXELFORMAT_RGBA32,actual.data(),tw*4),"shared artwork readback");
            if(mode==0)sharedPixels=actual;else require(sharedPixels==actual,"Systems/Favorites/Activity generated different covers");

            SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);view.render(renderer,640,480);
            view.setAnimationsEnabled(true);bool reflected=false;for(int t=0;t<200;++t){view.updateCoverReflection(t*100,true);reflected|=view.coverReflectionMoving();}require(reflected,"synthetic artwork did not acquire requested reflection");
            require(!IMG_SavePNG(screen.get(),(out/("view-"+std::to_string(variant)+"-"+std::to_string(mode)+".png")).c_str()),"640x480 save");
            if(mode==0){auto* previousTexture=view.selectedArtwork(renderer);view.selectIndex(1);require(view.selectedArtwork(renderer)!=previousTexture,"previous selection leaked before asynchronous original load");
                for(int tick=0;tick<300 && !view.selectedArtwork(renderer);++tick){view.updateArtwork(renderer,SDL_GetTicks());std::this_thread::sleep_for(std::chrono::milliseconds(10));}
                require(view.selectedArtwork(renderer) && view.selectedArtwork(renderer)!=previousTexture && !view.syntheticArtwork(),"asynchronous original did not replace the previous selection");}
            view.shutdown();
        }
    }
    require(variants.size()==12,"variant coverage");vintage::worker().stop();SDL_DestroyRenderer(renderer);
    auto stats=vintage::worker().statistics();std::cout<<"PASS 12 variants, 36 actual 640x480 views; worker bytes="<<stats.bytes<<" jobs="<<stats.jobs<<" hits="<<stats.cacheHits<<" last_ms="<<stats.lastMs<<'\n';
    IMG_Quit();TTF_Quit();SDL_Quit();return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
