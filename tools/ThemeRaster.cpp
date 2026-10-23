// Offline native-theme importer helper; not part of the installed launcher.
#include <SDL.h>
#include <SDL_image.h>
#include <pugixml.hpp>
#include <filesystem>
#include <iostream>
#include <algorithm>
#include <cmath>
#include <sstream>
int main(int argc,char** argv){
 try{
  if(argc!=5)throw std::runtime_error("Usage: theme-raster INPUT.svg OUTPUT.png MAX_WIDTH MAX_HEIGHT");
  const int width=std::stoi(argv[3]),height=std::stoi(argv[4]);
  if(width<1 || height<1 || width>2048 || height>2048 || std::filesystem::file_size(argv[1])>1024*1024)throw std::runtime_error("Raster input/output exceeds bounds");
  pugi::xml_document xml;if(!xml.load_file(argv[1]) || !xml.child("svg"))throw std::runtime_error("Invalid SVG");
  const auto svg=xml.child("svg");float w=svg.attribute("width").as_float(),h=svg.attribute("height").as_float();
  if(w<=0 || h<=0){float x,y;std::istringstream view(svg.attribute("viewBox").value());view>>x>>y>>w>>h;}
  if(!std::isfinite(w) || !std::isfinite(h) || w<1 || h<1 || w>8192 || h>8192 || w*h>16*1024*1024)throw std::runtime_error("SVG canvas exceeds bounds");
  auto* source=IMG_Load(argv[1]);if(!source)throw std::runtime_error(IMG_GetError());
  const float scale=std::min({1.0f,width/float(source->w),height/float(source->h)});
  auto* target=SDL_CreateRGBSurfaceWithFormat(0,std::max(1,int(source->w*scale)),std::max(1,int(source->h*scale)),32,SDL_PIXELFORMAT_RGBA32);
  bool ok=target && SDL_SetSurfaceBlendMode(source,SDL_BLENDMODE_NONE)==0 && SDL_BlitScaled(source,nullptr,target,nullptr)==0 && IMG_SavePNG(target,argv[2])==0;
  SDL_FreeSurface(source);SDL_FreeSurface(target);if(!ok)throw std::runtime_error("Cannot rasterize theme asset");return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
