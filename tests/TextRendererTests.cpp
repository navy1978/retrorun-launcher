#include "ui/TextRenderer.h"
#include "ui/ScrollingParagraph.h"
#include <filesystem>
#include <vector>
#include <stdexcept>
#include <iostream>
void require(bool value,const char* error){if(!value)throw std::runtime_error(error);}
int main(){
 try{
  SDL_setenv("SDL_VIDEODRIVER","dummy",1);require(SDL_Init(SDL_INIT_VIDEO)==0 && TTF_Init()==0,"SDL/TTF initialization failed");
  TTF_Font* font=nullptr;for(const char* path:{"/System/Library/Fonts/Supplemental/Arial.ttf","/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf"})if(std::filesystem::is_regular_file(path)){font=TTF_OpenFont(path,20);if(font)break;}require(font,"Missing test font");
  auto* surface=SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888);auto* renderer=SDL_CreateSoftwareRenderer(surface);require(renderer,"Missing software renderer");
  const auto clear=[&]{SDL_SetRenderDrawColor(renderer,0,0,0,255);SDL_RenderClear(renderer);TextMotion::beginFrame();};
  const auto pixels=[&]{std::vector<Uint32> p(640*480);require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,p.data(),640*4)==0,"Readback failed");return p;};
  {
   const SDL_Color white{255,255,255,255};const std::string label="A very long readable menu title with accents café";CenteredText text;
   const auto direct=[&](int offset){auto* glyphs=TTF_RenderUTF8_Blended(font,label.c_str(),white);auto* texture=SDL_CreateTextureFromSurface(renderer,glyphs);SDL_Rect source{offset,0,100,glyphs->h},dest{20,50-glyphs->h/2,100,glyphs->h};SDL_RenderCopy(renderer,texture,&source,&dest);SDL_DestroyTexture(texture);SDL_FreeSurface(glyphs);};
   clear();direct(0);const auto expected=pixels();clear();text.draw(renderer,font,label,20,50,255,100,0,TextAlign::Left,white,1000);require(pixels()==expected,"Overflow glyphs were resized instead of clipped at native size");
   require(TextMotion::pending && !TextMotion::due(1200) && TextMotion::due(2400),"Overflow hold/deadline incorrect");
   const auto motion=TextMotion::position(800,2200);clear();direct(motion.offset);const auto moved=pixels();clear();text.draw(renderer,font,label,20,50,255,100,0,TextAlign::Left,white,3200);require(pixels()==moved && moved!=expected,"Long text did not scroll at native font size");
   clear();text.draw(renderer,font,"Short",20,50,255,200,0,TextAlign::Left,white,5000);require(!TextMotion::pending,"Fitting text must not animate");
   clear();text.draw(renderer,font,label,620,50,255,100,0,TextAlign::Right,white,6000);require(TextMotion::pending,"Right-aligned values must scroll too");
   require(TextMotion::position(12,0).offset==0 && TextMotion::position(12,1900).offset==12,"Marquee endpoints lost");
   require(TextMotion::position(0,3000).offset==0,"Fitting text moved");
   ScrollingParagraph paragraph;const std::string description="This is a long achievement description that should wrap into several readable lines and scroll vertically without changing the configured font size.";
   const SDL_Rect bounds{40,100,190,60};SDL_Rect parent{45,110,175,40};SDL_RenderSetClipRect(renderer,&parent);
   clear();paragraph.draw(renderer,font,description,bounds,white,1000);const auto beginning=pixels();require(TextMotion::pending,"Long description did not request scrolling");
   SDL_Rect restored;SDL_RenderGetClipRect(renderer,&restored);require(SDL_RectEquals(&restored,&parent),"Description damaged caller clip");
   clear();paragraph.draw(renderer,font,description,bounds,white,4000);const auto scrolled=pixels();require(beginning!=scrolled,"Description did not scroll vertically");
   for(int y=0;y<480;++y)for(int x=0;x<640;++x)if(x<parent.x || x>=parent.x+parent.w || y<parent.y || y>=parent.y+parent.h)require(scrolled[y*640+x]==0xff000000,"Text escaped its clip");
   paragraph.clear();clear();paragraph.draw(renderer,font,description,bounds,white,5000,defaultThemeColors,true);
   require(!TextMotion::pending,"Manual reader scheduled automatic scrolling");
   const auto manualTop=pixels();require(paragraph.scroll(1),"Manual Down did not move a long paragraph");
   clear();paragraph.draw(renderer,font,description,bounds,white,5200,defaultThemeColors,true);
   const auto manualDown=pixels();require(manualTop!=manualDown,"Manual scroll changed no visible pixels");
   const auto offset=paragraph.offset();clear();paragraph.draw(renderer,font,description,bounds,white,100000,defaultThemeColors,true);
   require(offset==paragraph.offset() && pixels()==manualDown,"Manual reader moved without input");
   require(paragraph.scroll(-1,true) && paragraph.offset()==0,"Page Up did not return to the top");
   require(!paragraph.scroll(-1),"Manual reader scrolled above the top");
   paragraph.clear();require(!paragraph.scroll(1),"Closed paragraph kept stale scrolling state");
   SDL_RenderSetClipRect(renderer,nullptr);clear();paragraph.draw(renderer,font,"Short description",{20,100,400,100},white,5000);require(!TextMotion::pending,"Short paragraph must leave launcher idle");
   if(const char* path=SDL_getenv("RETRORUN_PREVIEW_DIR")){clear();text.draw(renderer,font,label,20,40,255,300,0,TextAlign::Left,white,6000);paragraph.draw(renderer,font,description,{20,100,300,140},white,6000);SDL_SaveBMP(surface,(std::filesystem::path(path)/"readable-text.bmp").c_str());}
  }
  SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);TTF_CloseFont(font);TTF_Quit();SDL_Quit();std::cout<<"Native-size glyphs, horizontal/vertical scroll, reset, timing, idle and clip bounds passed\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
