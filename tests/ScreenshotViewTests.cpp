#include "ui/ScreenshotView.h"
#include <SDL_image.h>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>
namespace fs=std::filesystem;
static void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
int main(){
 const auto root=fs::temp_directory_path()/("retrorun-gallery-view-"+std::to_string(getpid()));
 struct Cleanup{fs::path path;~Cleanup(){std::error_code error;fs::remove_all(path,error);}} cleanup{root};
 try {
  SDL_setenv("SDL_VIDEODRIVER","dummy",1);require(SDL_Init(SDL_INIT_VIDEO)==0 && TTF_Init()==0,"SDL init failed");
  require((IMG_Init(IMG_INIT_PNG)&IMG_INIT_PNG)!=0,"PNG unavailable");fs::create_directories(root);
  for(const auto size:{SDL_Point{200,100},SDL_Point{100,200},SDL_Point{150,150}}){
   SDL_Surface* surface=SDL_CreateRGBSurfaceWithFormat(0,size.x,size.y,32,SDL_PIXELFORMAT_RGBA32);
   require(surface,"Fixture surface failed");SDL_FillRect(surface,nullptr,SDL_MapRGBA(surface->format,20,150,50,255));
   require(IMG_SavePNG(surface,(root/(std::to_string(size.x)+".png")).c_str())==0,"Fixture PNG failed");SDL_FreeSurface(surface);
  }
  std::ofstream(root/"corrupt.png")<<"corrupt image";
  const unsigned char bomb[]={137,80,78,71,13,10,26,10,0,0,0,13,'I','H','D','R',0,1,0,0,0,1,0,0};
  {std::ofstream out(root/"oversized.png",std::ios::binary);out.write(reinterpret_cast<const char*>(bomb),sizeof(bomb));}
  fs::last_write_time(root/"oversized.png",fs::file_time_type::clock::now()+std::chrono::hours(2));
  fs::last_write_time(root/"100.png",fs::file_time_type::clock::now()+std::chrono::hours(1));
  ScreenshotView view;require(view.initialize(),"Gallery font failed");view.refresh({root});
  for(const auto size:{SDL_Point{320,240},SDL_Point{640,480},SDL_Point{1280,720}}){
   SDL_Surface* surface=SDL_CreateRGBSurfaceWithFormat(0,size.x,size.y,32,SDL_PIXELFORMAT_ARGB8888);require(surface,"Output surface failed");
   SDL_Renderer* renderer=SDL_CreateSoftwareRenderer(surface);require(renderer,"Renderer failed");
   auto capture=[&] {SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);view.render(renderer,size.x,size.y);std::vector<Uint32> data(size.x*size.y);require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,data.data(),size.x*4)==0,"Readback failed");return data;};
   for(int i=0;i<5;++i) {
    const auto image=capture();require(capture()==image,"Static gallery changed without input");
    view.toggleExpanded();const auto fit=capture();view.zoom(1);const auto zoomed=capture();
    view.pan(1,1);capture();view.zoom(-1);require(capture()==fit,"Screenshot zoom-out must restore fit");view.collapse();
    // The selected image is cached even if its underlying file disappears.
    if(i==0){for(const auto& path:fs::directory_iterator(root))if(path.path().extension()==".png" && path.path().filename()=="oversized.png")fs::remove(path.path());require(capture()==image,"Failed decode must stay cached until explicit refresh");}
    if(i==1){fs::rename(root/"100.png",root/"100.tmp");require(capture()==image,"Decoded PNG must remain cached across unchanged frames");fs::rename(root/"100.tmp",root/"100.png");}
    view.next();
   }
   view.clearTextures();require(!capture().empty(),"Renderer cache recreation failed");
   if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR");directory && size.x==640)require(IMG_SavePNG(surface,(fs::path(directory)/"screenshots.png").c_str())==0,"Preview failed");
   view.clearTextures();SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);
  }
  for(int i=0;i<6;++i)fs::copy_file(root/"200.png",root/("extra-"+std::to_string(i)+".png"));
  view.refresh({root});view.resetSelection();
  auto* output=SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888);require(output,"Overflow surface failed");
  auto* drawer=SDL_CreateSoftwareRenderer(output);require(drawer,"Overflow renderer failed");
  const auto frame=[&]{SDL_SetRenderDrawColor(drawer,18,18,22,255);SDL_RenderClear(drawer);view.render(drawer,640,480);};
  frame();require((static_cast<Uint32*>(output->pixels)[77*output->pitch/4+617]&0xffffff)==0xebebf0,"Long screenshot list must show its top scrollbar");
  const auto thumbCenter=[&]{int sum=0,count=0;for(int y=72;y<400;++y)if((static_cast<Uint32*>(output->pixels)[y*output->pitch/4+617]&0xffffff)==0xebebf0){sum+=y;++count;}require(count>0,"Scrollbar thumb missing");return sum/count;};
  const int initialThumb=thumbCenter();view.previous();frame();require(thumbCenter()>initialThumb,"Screenshot scrollbar must follow the last item");
  if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR"))IMG_SavePNG(output,(fs::path(directory)/"screenshots-overflow.png").c_str());
  const auto zoomRoot=root/"zoom-fixture";fs::create_directories(zoomRoot);
  fs::copy_file(root/"100.png",zoomRoot/"portrait.png");view.refresh({zoomRoot});view.toggleExpanded();
  const auto pixels=[&]{frame();std::vector<Uint32> data(640*480);SDL_RenderReadPixels(drawer,nullptr,SDL_PIXELFORMAT_ARGB8888,data.data(),640*4);return data;};
  const auto fit=pixels();view.zoom(1);require(pixels()!=fit,"Expanded screenshot zoom must enlarge a decoded image");
  view.zoom(1);view.pan(1,1);pixels();view.zoom(-1);view.zoom(-1);require(pixels()==fit,"Screenshot zoom-out did not restore fit");
  view.zoom(-1);require(pixels()==fit,"Screenshot zoom-out wrapped below fit");view.collapse();
  view.clearTextures();SDL_DestroyRenderer(drawer);SDL_FreeSurface(output);
  view.refresh({root/"missing"});require(view.loaded(),"Empty refresh lost loaded state");
  view.shutdown();view.shutdown();IMG_Quit();TTF_Quit();SDL_Quit();
  std::cout<<"Gallery lazy loading, corrupted/oversized PNG fallback, selection, expand and renderer lifetime passed\n";
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
