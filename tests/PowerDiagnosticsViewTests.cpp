#include "ui/PowerDiagnostics.h"
#include "ui/OptionsMenu.h"
#include "ui/ThemeColors.h"
#include "i18n/Messages.h"
#include <SDL.h>
#include <SDL_ttf.h>
#include <SDL_image.h>
#include <filesystem>
#include <stdexcept>
#include <iostream>
static void check(bool value,const char* why){if(!value)throw std::runtime_error(why);}
int main(int argc,char** argv){try{
 check(argc>=2,"fixture directory required");SDL_setenv("SDL_VIDEODRIVER","dummy",1);check(SDL_Init(SDL_INIT_VIDEO)==0,"SDL failed");check(TTF_Init()==0,"TTF failed");
 {
 if(argc>2)check(Messages::select("it",argv[2]),"Italian catalog unavailable");
 OptionsMenu menu;
 for(auto size:{SDL_Point{320,240},SDL_Point{640,480},SDL_Point{1280,720}}){
 auto* surface=SDL_CreateRGBSurfaceWithFormat(0,size.x,size.y,32,SDL_PIXELFORMAT_ARGB8888);check(surface,"surface failed");auto* renderer=SDL_CreateSoftwareRenderer(surface);check(renderer,"renderer failed");
 auto show=[&](const char* state){
  BatteryMonitor monitor;monitor.initialize(0,std::filesystem::path(argv[1])/state);monitor.setDiagnosticsActive(true,0);
  for(unsigned t=0;t<=60000;t+=1000)monitor.poll(t);
  auto rows=powerDiagnosticRows(monitor.information(),monitor.statistics());
  menu.openUtility(tr("DIAGNOSTICS"),{},false);menu.setUtilityFullScreen();
  auto update=[&]{menu.setUtilityRows(rows.labels);menu.setUtilityValues(rows.values,{});menu.setUtilityDecorations(rows.decorations);};update();
  auto render=[&](const std::string& name){SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);menu.render(renderer,size.x,size.y);SDL_RenderPresent(renderer);
   if(const auto* output=SDL_getenv("RETRORUN_PREVIEW_DIR")){std::filesystem::create_directories(output);IMG_SavePNG(surface,(std::filesystem::path(output)/(name+"-"+std::to_string(size.x)+".png")).c_str());}};
  render(std::string(state)+"-top");
  // Healthy status and charge bar use existing gold/track semantics.
  int gold=0;for(int y=0;y<size.y;++y)for(int x=0;x<size.x;++x){auto p=static_cast<Uint32*>(surface->pixels)[y*surface->pitch/4+x];if((p&0xffffff)==0xffcd40)++gold;}
  check(gold>0,"healthy/gold state missing");
  for(unsigned i=0;i<rows.labels.size()-1;++i)menu.handle(OptionsMenu::Action::Down);
  const auto selected=menu.utilitySelection();update();check(menu.utilitySelection()==selected,"1Hz update lost scroll position");render(std::string(state)+"-power");
  if(size.x==640){int title=0;for(int y=20;y<45;++y)for(int x=200;x<450;++x){const auto pixel=static_cast<Uint32*>(surface->pixels)[y*surface->pitch/4+x];if((pixel&0xffffff)==0xebebf0)++title;}check(title>40,"scrolling overwrote the pinned Diagnostic title");}
  check(menu.handle(OptionsMenu::Action::Back)==OptionsMenu::Request::UtilityBack,"back navigation changed");
  menu.close();
 };
 show("rg351mp-discharging");show("rg351mp-charging");
 menu.shutdown();SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);
 }
 }
 TTF_Quit();SDL_Quit();std::cout<<"Power diagnostic theme rows/bar, paging, update position and back navigation PASS at 320/640/1280\n";
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}}
