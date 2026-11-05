#include "artwork/VintageCoverAssets.h"
#include "ui/GameListView.h"
#include <chrono>
#include <iostream>
#include <algorithm>
#include <thread>
#include <sys/resource.h>
#include <unistd.h>
using Clock=std::chrono::steady_clock;
int main(int argc,char** argv){
 if(argc!=3)return 1;std::filesystem::path source=argv[1],output=argv[2];std::filesystem::create_directories(output);
 SDL_setenv("SDL_VIDEODRIVER","dummy",1);SDL_setenv("XDG_CACHE_HOME",(output/"xdg").c_str(),1);if(SDL_Init(SDL_INIT_VIDEO)||TTF_Init())return 2;IMG_Init(IMG_INIT_PNG);
 vintage::Request r;r.system="gb";r.systemName="Game Boy";r.root="benchmark";r.relative="test.gb";r.resources=source/"resources/themes/default/no-cover";r.font=r.resources/"font.ttf";r.logo=source/"resources/themes/default/icons/systems/gb.png";r.cache=output/("cold-"+std::to_string(getpid()));
 auto summary=[](const char* name,std::vector<double> values){std::sort(values.begin(),values.end());std::cout<<name<<"_ms p50="<<values[values.size()/2]<<" p95="<<values[std::min(values.size()-1,values.size()*95/100)]<<'\n';};
 std::vector<double> cold,warm;for(int pass=0;pass<2;++pass)for(int i=0;i<24;++i){r.title="Benchmark game "+std::to_string(i);auto start=Clock::now();auto result=vintage::compose(r);if(!result.surface)return 3;(pass?warm:cold).push_back(std::chrono::duration<double,std::milli>(Clock::now()-start).count());}summary("cold",cold);summary("warm_disk",warm);
 vintage::Worker w;std::uint64_t ticket=0;auto start=Clock::now();for(int i=0;i<1000;++i){r.title="Scroll "+std::to_string(i);ticket=w.request(r,200);}const auto enqueue=std::chrono::duration<double,std::milli>(Clock::now()-start).count();vintage::Result result;while(!w.take(ticket,result))std::this_thread::sleep_for(std::chrono::milliseconds(5));const auto stats=w.statistics();std::cout<<"rapid_navigation requests=1000 enqueue_ms="<<enqueue<<" composed_jobs="<<stats.jobs<<" queue="<<stats.queued<<" surface_bytes="<<stats.bytes<<" last_job_ms="<<stats.lastMs<<'\n';w.stop();
 auto screen=vintage::own(SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_RGBA32));auto renderer=SDL_CreateSoftwareRenderer(screen.get());configureThemeAssets({source/"resources/themes/default"});
 System system;system.name="gb";Game game;game.name="Tetris";game.path="/roms/Tetris.gb";game.systemId="gb";GameListView view;if(!view.initialize())return 4;view.setContent(&system,{game});for(int i=0;i<300 && !view.syntheticArtwork();++i){view.updateArtwork(renderer,SDL_GetTicks());std::this_thread::sleep_for(std::chrono::milliseconds(10));}view.render(renderer,640,480);
 std::vector<double> frames;for(int i=0;i<200;++i){start=Clock::now();view.render(renderer,640,480);frames.push_back(std::chrono::duration<double,std::milli>(Clock::now()-start).count());}summary("stable_software_frame",frames);view.shutdown();vintage::worker().stop();SDL_DestroyRenderer(renderer);
 struct rusage usage{};getrusage(RUSAGE_SELF,&usage);std::cout<<"peak_rss_linux_kib="<<usage.ru_maxrss<<'\n';IMG_Quit();TTF_Quit();SDL_Quit();return 0;
}
