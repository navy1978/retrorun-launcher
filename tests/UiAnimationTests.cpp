#include "ui/SelectionMotion.h"
#include "ui/MenuItemVisual.h"
#include "ui/CoverPresentation.h"
#include "ui/ArtworkTextureCache.h"
#include <iostream>
#include <stdexcept>
static void require(bool value,const char* why){if(!value)throw std::runtime_error(why);}
int main(){try{
    SelectionMotion motion;motion.selected(100);motion.row(20,0,30,100);
    motion.selected(300);motion.row(50,0,30,300);
    require(motion.position(300)==20 && motion.rowMoving(350),"Highlight must start at old row and ease");
    require(motion.position(350)>40 && motion.position(410)==50,"Highlight easing/end incorrect");
    motion.selected(350);motion.row(80,0,30,350);
    require(!motion.rowMoving(350) && motion.position(350)==80,"Rapid input must snap, not queue");
    motion.selected(600);motion.row(50,1,30,600);
    require(!motion.rowMoving(600),"Viewport changes must not slide through unrelated rows");
    require(motion.sweep(2099)<0 && motion.sweep(2100)==0 && motion.sweep(2699)>0 && motion.sweep(2700)<0,"Sweep idle/duration incorrect");
    require(motion.sweep(6099)<0 && motion.sweep(6100)<0 && motion.nextSweep(6100)==0,"Completed sweep must stay idle until selection changes");
    motion.selected(7000);require(motion.sweep(8500)==0,"New selection must rearm one sweep");
    motion.setLevel(AnimationLevel::Reduced);motion.selected(0);require(motion.sweep(1500)<0,"Reduced must suppress sweep");
    motion.setLevel(AnimationLevel::Off);motion.row(0,0,30,0);motion.selected(200);motion.row(30,0,30,200);require(!motion.rowMoving(200),"Off must snap");
    motion.setLevel(AnimationLevel::Full);motion.selected(0xfffffff0u);require(motion.sweep(Uint32(0xfffffff0u+1500u))==0,"Monotonic tick rollover broken");
    SDL_setenv("SDL_VIDEODRIVER","dummy",1);require(!SDL_Init(SDL_INIT_VIDEO),"SDL init");
    auto* screen=SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888);auto* renderer=SDL_CreateSoftwareRenderer(screen);require(renderer,"Renderer");
    {
        vintage::Result result;result.surface={SDL_CreateRGBSurfaceWithFormat(0,512,512,32,SDL_PIXELFORMAT_RGBA32),SDL_FreeSurface};result.key="first";
        SDL_FillRect(result.surface.get(),nullptr,SDL_MapRGBA(result.surface->format,200,20,30,255));
        ArtworkTextureCache cache;Game game;game.path="first";game.name="First";
        auto pinned=cache.put(renderer,game,result);require(pinned && cache.find(game)==pinned,"Hot cover must reuse texture");
        auto* texture=pinned->value;require(cache.put(renderer,game,result)->value==texture,"Same result uploaded twice");
        for(int i=0;i<20;++i){Game other;other.path=std::to_string(i);other.name=other.path;result.key=other.path;require(bool(cache.put(renderer,other,result)),"Cache insert");}
        int width=0,height=0;require(!SDL_QueryTexture(pinned->value,nullptr,nullptr,&width,&height) && width==512,"Pinned texture freed on eviction");
        require(cache.bytes()<=ArtworkTextureCache::budget,"Texture LRU exceeded budget");
        cache.clear();require(!SDL_QueryTexture(pinned->value,nullptr,nullptr,&width,&height),"Handle must survive cache clear");
        FramedImage frame;CoverPresentation cover;
        SDL_Rect bounds{20,40,180,240};SDL_SetRenderDrawColor(renderer,1,2,3,4);SDL_RenderSetScale(renderer,1,1);SDL_Rect clip{5,6,400,300};SDL_RenderSetClipRect(renderer,&clip);
        cover.prepare(renderer,frame,pinned->value,false,bounds,nullptr,{1,1},1,AnimationLevel::Full,true,{18,18,22,255},100);
        cover.prepare(renderer,frame,pinned->value,false,bounds,nullptr,{1,1},2,AnimationLevel::Full,true,{18,18,22,255},300);
        require(cover.active(300) && cover.metadataAlpha(300)==0 && cover.metadataAlpha(440)==255 && !cover.active(470),"Cover/metadata clocks");
        SDL_Rect actual{};SDL_RenderGetClipRect(renderer,&actual);require(actual.x==clip.x && actual.y==clip.y && SDL_GetRenderTarget(renderer)==nullptr,"Cover capture leaked renderer state");
        for(Uint32 now=300;now<470;now+=17){cover.draw(renderer,bounds,now);require(cover.bytes()<=2*512*512*4,"Cover snapshot budget");}
        cover.prepare(renderer,frame,pinned->value,false,{0,0,800,600},nullptr,{1,1},3,AnimationLevel::Full,true,{18,18,22,255},500);require(cover.bytes()<=2*512*512*4,"High-resolution snapshot must use bounded bucket");
        // The flat frame extends beyond a square cover's allocation. Its outer
        // edge must already be present in the cached crossfade, not appear later.
        cover.clear();SDL_RenderSetClipRect(renderer,nullptr);SDL_RenderSetScale(renderer,1,1);
        frame.setCoverStyle(CoverStyle::Flat);const SDL_Rect square{40,40,100,100};
        cover.prepare(renderer,frame,pinned->value,false,square,nullptr,{1,1},10,AnimationLevel::Full,false,{18,18,22,255},1000);
        cover.prepare(renderer,frame,pinned->value,false,square,nullptr,{1,1},11,AnimationLevel::Full,true,{18,18,22,255},1200);
        SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);require(cover.draw(renderer,square,1369),"Crossfade missing");
        Uint32 edge=0;const SDL_Rect edgePixel{38,80,1,1};SDL_RenderReadPixels(renderer,&edgePixel,SDL_PIXELFORMAT_ARGB8888,&edge,4);
        require((edge&0xffffff)!=0x121216,"Frame cropped out of the transition snapshot");
        cover.clear();require(!cover.active(600) && cover.bytes()==0,"Cover cancellation leaks snapshots");
    }
    SDL_RenderSetClipRect(renderer,nullptr);SDL_RenderSetScale(renderer,1,1);
    SelectionLight::configure(AnimationLevel::Off,SDL_GetTicks());TextMotion::beginFrame();
    drawMenuItem(renderer,{5,5,200,24},{true,false,true},defaultThemeColors);
    require(!TextMotion::pending,"Off menu highlight scheduled decorative work");
    SelectionLight::configure(AnimationLevel::Full,SDL_GetTicks());TextMotion::beginFrame();
    drawMenuItem(renderer,{5,5,200,24},{true,false,true},defaultThemeColors);
    require(TextMotion::pending,"Menu highlight did not schedule idle sweep");
    SDL_Rect savedClip{7,8,100,80};SDL_RenderSetClipRect(renderer,&savedClip);SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_NONE);SDL_SetRenderDrawColor(renderer,11,22,33,44);
    SelectionLight::phase(renderer,{5,5,200,24},.5f,true);
    SDL_Rect restored{};SDL_RenderGetClipRect(renderer,&restored);SDL_BlendMode restoredBlend;SDL_GetRenderDrawBlendMode(renderer,&restoredBlend);Uint8 rr,gg,bb,aa;SDL_GetRenderDrawColor(renderer,&rr,&gg,&bb,&aa);
    require(restored.x==7 && restored.y==8 && restored.w==100 && restored.h==80 && restoredBlend==SDL_BLENDMODE_NONE && rr==11 && gg==22 && bb==33 && aa==44,"Shared light leaked clip/blend/color state");
    SelectionLight::configure(AnimationLevel::Reduced,SDL_GetTicks());TextMotion::beginFrame();drawMenuItem(renderer,{5,5,200,24},{true,false,true},defaultThemeColors);require(!TextMotion::pending,"Reduced mode scheduled idle sweep");
    SDL_DestroyRenderer(renderer);SDL_FreeSurface(screen);SDL_Quit();std::cout<<"Animation clocks, clipping, rapid navigation, cache ownership and budgets passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
