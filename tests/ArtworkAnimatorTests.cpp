#include "ui/ArtworkAnimator.h"
#include <iostream>
#include <vector>
#include <stdexcept>
#include <limits>
#include <chrono>

static void require(bool ok,const char* text){if(!ok)throw std::runtime_error(text);}
static bool rectEqual(SDL_Rect a,SDL_Rect b){return SDL_RectEquals(&a,&b);}
int main(){
 try{
    ArtworkAnimator model;
    require(!model.active() && model.frameDelay()==0,"New animator must be inactive");model.select(true);require(!model.active(),"Disabled animator started");
    model.setEnabled(true);require(model.frameDelay()==16,"Acquisition must request fast frames");require(model.state()==ArtworkAnimator::State::Acquire,"Enable must acquire current artwork");
    require(!model.update(std::numeric_limits<float>::quiet_NaN()),"Invalid delta accepted");
    model.update(8);require(model.state()==ArtworkAnimator::State::Acquire,"Long pause skipped acquisition");
    model.update(.1f);model.update(.02f);require(model.state()==ArtworkAnimator::State::Idle,"Acquisition must end after 220 ms");
    require(model.frameDelay()==50,"Quiet breathing should use the existing frame wait");
    for(int i=0;i<500;++i){model.update(.016f);const auto sample=model.sample();require(sample.brightness>=.879f && sample.brightness<=1.001f,"Breathing is too strong");require(sample.scan<0 || sample.scan<=1,"Scan escaped phase");}
    ArtworkAnimator cadence(1);cadence.setEnabled(true);cadence.select(true);
    for(int i=0;i<32;++i)cadence.update(.1f);
    require(cadence.sample().scan<0,"Scan still uses the former short pause");
    for(int i=0;i<28;++i)cadence.update(.1f);
    require(cadence.sample().scan>=0,"Scan did not start after doubled pause");
    // Coin flips happen once per scan cycle; fixed seeds make the probability
    // and continuity coverage reproducible without time-dependent tests.
    ArtworkAnimator randomised(17);randomised.setEnabled(true);randomised.select(true);
    int scans=0,skips=0,glitches=0;bool scanSeen=false,glitchSeen=false;int cycle=0;
    for(int tick=0;tick<65000;++tick){
        randomised.update(.01f);const auto value=randomised.sample();
        const int nextCycle=int((tick*.01f-.22f)/6.5f);
        if(nextCycle>cycle){(scanSeen?scans:skips)++;scanSeen=false;cycle=nextCycle;}
        scanSeen=scanSeen || value.scan>=0;
        if(value.glitch>=0 && !glitchSeen)++glitches;
        glitchSeen=value.glitch>=0;
    }
    require(scans>30 && scans<70 && skips>30,"Scan probability is not approximately half");
    require(glitches>15,"Shared interference cue never runs");
    randomised.select(true);require(randomised.sample().glitch<0,"Selection retained previous glitch");
    // All profiles retain the common effects, with one exclusive effect slot.
    for(const auto profile:{ArtworkAnimator::Profile::Settings,ArtworkAnimator::Profile::About,ArtworkAnimator::Profile::Screenshots,ArtworkAnimator::Profile::FreeGames,ArtworkAnimator::Profile::DemoScene,ArtworkAnimator::Profile::Achievements}){
        ArtworkAnimator common(17),specific(17);specific.setProfile(profile);
        common.setEnabled(true);specific.setEnabled(true);common.select(true);specific.select(true);
        bool sawScan=false,sawGlitch=false,sawDetail=false;
        float lastDetail=-100,priorDetail=-1;int details=0;
        for(int tick=0;tick<6000;++tick){common.update(.01f);specific.update(.01f);
            const auto value=specific.sample();
            require((value.scan>=0)+(value.glitch>=0)+(value.detail>=0)<=1,"Artwork effects overlapped");
            require(common.sample().brightness==value.brightness && common.sample().acquisition==value.acquisition,"Profile changed shared base animation");
            sawScan=sawScan || value.scan>=0;sawGlitch=sawGlitch || value.glitch>=0;sawDetail=sawDetail || value.detail>=0;
            if(value.detail>=0 && priorDetail<0){
                require(tick*.01f-lastDetail>=17.8f,"Custom cue repeats too frequently");
                lastDetail=tick*.01f;++details;
            }
            priorDetail=value.detail;
        }
        require(sawScan && sawGlitch && sawDetail,"Profile permanently lost a shared or custom effect");
        require(details<=3,"Custom cue dominates the common animations");
    }
    ArtworkAnimator blocked(1);blocked.setProfile(ArtworkAnimator::Profile::ContinuePlaying);
    blocked.setEnabled(true);blocked.select(true);
    for(int tick=0;tick<1000;++tick){blocked.update(.01f);
        require(blocked.sample().glitch<0,"Interference queued behind the initial custom effect");}
    ArtworkAnimator slow,fast;slow.setEnabled(true);fast.setEnabled(true);slow.select(true);fast.select(true);
    for(int i=0;i<30;++i)slow.update(1.f/30);for(int i=0;i<120;++i)fast.update(1.f/120);
    require(std::abs(slow.sample().brightness-fast.sample().brightness)<.0001f,"Animation depends on frame count");
    for(int i=0;i<1000;++i){model.select(true);model.update(.01f);require(model.state()==ArtworkAnimator::State::Acquire && model.sample().acquisition<.05f,"Rapid selection queued stale animation");}
    model.select(false);require(!model.active(),"Missing artwork kept animating");
    SDL_setenv("SDL_VIDEODRIVER","dummy",1);require(SDL_Init(SDL_INIT_VIDEO)==0,"SDL init failed");
    auto* screen=SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888);require(screen,"Screen fixture failed");
    auto* renderer=SDL_CreateSoftwareRenderer(screen);require(renderer,"Renderer fixture failed");
    auto* art=SDL_CreateRGBSurfaceWithFormat(0,120,160,32,SDL_PIXELFORMAT_RGBA32);require(art,"Artwork fixture failed");SDL_FillRect(art,nullptr,0);
    const auto red=SDL_MapRGBA(art->format,255,48,79,255);
    for(int i=0;i<10;++i){SDL_Rect line{12,12+i*14,96,2};SDL_FillRect(art,&line,red);}
    auto* texture=SDL_CreateTextureFromSurface(renderer,art);SDL_FreeSurface(art);require(texture,"Texture fixture failed");
    SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_BLEND);SDL_SetTextureAlphaMod(texture,173);SDL_SetTextureColorMod(texture,221,201,191);
    const SDL_Rect source{0,0,120,160},destination{340,110,180,240},preview{320,90,250,280},effect{358,128,144,210},oldClip{335,100,200,250};
    std::vector<Uint32> pixels(640*480);
    auto capture=[&](const ArtworkAnimator& animation,SDL_Color status=defaultThemeColors.active){
        SDL_RenderSetClipRect(renderer,nullptr);SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);
        SDL_RenderSetClipRect(renderer,&oldClip);SDL_SetRenderDrawColor(renderer,31,47,59,71);SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_ADD);
        require(animation.render(renderer,texture,source,destination,preview,effect,173,{195,0,25,255},status),"Artwork render failed");
        SDL_Rect clip{};SDL_RenderGetClipRect(renderer,&clip);SDL_BlendMode blend;Uint8 r,g,b,a,alpha,tr,tg,tb;
        SDL_GetRenderDrawBlendMode(renderer,&blend);SDL_GetRenderDrawColor(renderer,&r,&g,&b,&a);
        SDL_GetTextureAlphaMod(texture,&alpha);SDL_GetTextureColorMod(texture,&tr,&tg,&tb);
        require(SDL_RenderIsClipEnabled(renderer) && rectEqual(clip,oldClip),"Renderer clip leaked");
        require(blend==SDL_BLENDMODE_ADD && r==31 && g==47 && b==59 && a==71,"Renderer blend/color leaked");
        require(alpha==173 && tr==221 && tg==201 && tb==191,"Cached texture modulation leaked");
        require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,"Readback failed");return pixels;
    };
    ArtworkAnimator animation(1);const auto disabled=capture(animation);
    animation.setEnabled(true);animation.select(true);const auto acquired0=capture(animation);
    animation.update(.1f);const auto acquired1=capture(animation);require(acquired0!=acquired1 && disabled!=acquired0,"Acquisition is invisible");
    for(int i=0;i<59;++i)animation.update(.1f);
    // SDL versions round scaled source strokes differently. Select a scan
    // position with a genuinely transparent probe, rather than assuming one
    // fixed time falls between the fixture's horizontal strokes everywhere.
    for(int tick=0;tick<40;++tick){
        const int y=effect.y+int(animation.sample().scan*(effect.h-2));
        if(animation.sample().scan>=0 && y>=oldClip.y && y+1<oldClip.y+oldClip.h &&
           (disabled[y*640+effect.x+1]==0xff121216 || disabled[(y+1)*640+effect.x+1]==0xff121216))break;
        animation.update(.01f);
    }
    const auto scan=capture(animation);
    require(scan!=disabled,"Idle effects are invisible");
    // Measure the moving line on transparent content, independently of the
    // breathing texture alpha. It must be visible without washing the panel.
    const int scanThickness=2;
    const int scanY=effect.y+int(animation.sample().scan*(effect.h-scanThickness));
    bool visibleScan=false;
    for(int y=scanY;y<scanY+scanThickness;++y){
        const auto index=y*640+effect.x+1;
        if(disabled[index]!=0xff121216)continue;
        Uint8 sr,sg,sb,sa;SDL_GetRGBA(scan[index],screen->format,&sr,&sg,&sb,&sa);
        require(sr>100 && sr<=195 && sg<=18 && sb<=32,"Scan line is too dim or washes the artwork");
        visibleScan=true;
    }
    require(visibleScan,"No independently visible scan pixels");
    for(int y=0;y<480;++y)for(int x=0;x<640;++x)
        if(x<preview.x || x>=preview.x+preview.w || y<preview.y || y>=preview.y+preview.h ||
           x<oldClip.x || x>=oldClip.x+oldClip.w || y<oldClip.y || y>=oldClip.y+oldClip.h)
            require(scan[y*640+x]==0xff121216,"Animation escaped preview/previous clip");
    animation.setEnabled(false);require(capture(animation)==disabled,"OFF must preserve the exact static rendering");
    for(const auto profile:{ArtworkAnimator::Profile::Settings,ArtworkAnimator::Profile::About}){
        ArtworkAnimator plain(1),specific(1);specific.setProfile(profile);
        plain.setEnabled(true);specific.setEnabled(true);plain.select(true);specific.select(true);
        for(int tick=0;tick<400 && specific.sample().detail<.2f;++tick){plain.update(.1f);specific.update(.1f);}
        require(specific.sample().detail>=.2f,"Custom cue never acquired its effect slot");
        require(capture(plain)!=capture(specific),"Settings/About profile is visually identical to generic artwork");
    }
    for(const auto name:{"last-played","archive","media","tests","settings","about","screenshots","free-games","demoscene","continue-playing"}){
        ArtworkAnimator plain(1),specific(1);specific.setProfile(ArtworkAnimator::profile(name));
        plain.setEnabled(true);specific.setEnabled(true);plain.select(true);specific.select(true);
        bool different=false;
        for(int tick=0;tick<400;++tick){plain.update(.1f);specific.update(.1f);
            const auto generic=capture(plain),custom=capture(specific);different=generic!=custom || different;
            if((std::string_view(name)=="settings" || std::string_view(name)=="about") &&
               plain.sample().scan<0 && plain.sample().glitch<0 && specific.sample().scan<0 && specific.sample().glitch<0)
                for(int y=0;y<480;++y)for(int x=0;x<640;++x)
                    if(x<effect.x || x>effect.x+effect.w*2/5 || y<effect.y || y>effect.y+effect.h*3/10)
                        require(custom[y*640+x]==generic[y*640+x],"Small detail moved or rescaled the illustration");
            if(std::string_view(name)=="continue-playing" && plain.sample().scan<0 && plain.sample().glitch<0 &&
               specific.sample().scan<0 && specific.sample().glitch<0)
                for(std::size_t pixel=0;pixel<custom.size();++pixel)if(disabled[pixel]==0xff121216 && custom[pixel]!=generic[pixel]){
                    // SDL software versions round clipped, scaled ADD copies
                    // differently at ink edges. Allow their two-pixel sampling
                    // footprint, but no detached marks in the clear background.
                    bool nearInk=false;const int x=pixel%640,y=pixel/640;
                    for(int dy=-2;dy<=2;++dy)for(int dx=-2;dx<=2;++dx)
                        if(x+dx>=0 && x+dx<640 && y+dy>=0 && y+dy<480 && disabled[(y+dy)*640+x+dx]!=0xff121216)nearInk=true;
                    require(nearInk,"Resume effect added detached marks outside the illustration");
                }
        }
        require(different,"New profile has no visible effect");
    }
    // Every profile must share immediate selection cancellation and preserve
    // renderer/texture state even during its optional overlay window.
    for(const auto name:{"default","last-played","screenshots","achievements","diagnostic","settings","about","logs","scripts","files","backup","archive","media","tests","free-games","demoscene","continue-playing"}){
        animation.setProfile(ArtworkAnimator::profile(name));animation.setEnabled(true);animation.select(true);
        for(int tick=0;tick<85;++tick){animation.update(.1f);capture(animation);}
        animation.select(true);require(animation.state()==ArtworkAnimator::State::Acquire,"Profile queued old selection effects");
        animation.setEnabled(false);require(capture(animation)==disabled,"Profile leaked into OFF rendering");
    }
    animation.setProfile(ArtworkAnimator::Profile::Achievements);animation.setEnabled(true);animation.select(true);
    for(int tick=0;tick<4000 && (animation.sample().detail<.45f || animation.sample().detail>.55f);++tick)animation.update(.01f);
    const auto customStatus=capture(animation,{30,220,90,255});
    const int cueGap=std::clamp(preview.h/65,3,5)*3;
    Uint8 cr,cg,cb,ca;SDL_GetRGBA(customStatus[(effect.y+effect.h/32+cueGap)*640+effect.x+effect.w/16+cueGap],screen->format,&cr,&cg,&cb,&ca);
    require(cr>50 && cg<45,"Achievement animation did not use the primary theme accent");
    // Every source stroke stays in place through long idle periods. Scans and
    // small HUD cues may add light; they must not cut holes into the drawing.
    animation.setProfile(ArtworkAnimator::Profile::Default);animation.select(true);
    for(int tick=0;tick<240;++tick){
        animation.update(.1f);const auto stable=capture(animation);
        if(animation.sample().glitch<0)for(int y=effect.y;y<effect.y+effect.h;++y)for(int x=effect.x;x<effect.x+effect.w;++x)
            if(disabled[y*640+x]!=0xff121216)require(stable[y*640+x]!=0xff121216,"Idle animation removed a source stroke");
    }
    animation.setEnabled(false);require(capture(animation)==disabled,"Idle effects persisted after OFF");
    require(ArtworkAnimator::profile("unknown")==ArtworkAnimator::Profile::Default,"Unknown profile must use generic effects");
    // Clipping entirely outside the preview must restore state even on early return.
    const SDL_Rect outside{0,0,20,20};SDL_RenderSetClipRect(renderer,&outside);animation.setEnabled(true);
    require(animation.render(renderer,texture,source,destination,preview,effect,173,{195,0,25,255}),"Empty clip failed");
    SDL_Rect clip{};SDL_RenderGetClipRect(renderer,&clip);require(rectEqual(clip,outside),"Empty intersection leaked clip");
    SDL_RenderSetClipRect(renderer,nullptr);
    // Isolate primitives from artwork pixels: every profile must follow the
    // primary red accent, even when the optional status color is green.
    auto* empty=SDL_CreateRGBSurfaceWithFormat(0,120,160,32,SDL_PIXELFORMAT_RGBA32);
    require(empty,"Transparent theme fixture failed");SDL_FillRect(empty,nullptr,0);
    auto* transparent=SDL_CreateTextureFromSurface(renderer,empty);SDL_FreeSurface(empty);
    require(transparent,"Transparent theme texture failed");SDL_SetTextureBlendMode(transparent,SDL_BLENDMODE_BLEND);
    for(const auto name:{"screenshots","free-games","demoscene","achievements","last-played","diagnostic","archive","media","tests","logs","scripts","files","backup"}){
        ArtworkAnimator themed(1);const auto profile=ArtworkAnimator::profile(name);themed.setProfile(profile);themed.setEnabled(true);themed.select(true);
        for(int tick=0;tick<4000 && (themed.sample().detail<.35f || themed.sample().detail>.7f);++tick)themed.update(.01f);
        require(themed.sample().detail>=.35f && themed.sample().detail<=.7f,"Custom accent cue never ran");
        SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);
        require(themed.render(renderer,transparent,source,destination,preview,effect,230,{230,0,0,255},{0,255,0,255}),"Primary accent render failed");
        require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,"Accent readback failed");
        bool colored=false;for(const auto pixel:pixels){
            require(((pixel>>8)&255)<=18 && (pixel&255)<=22,"Animation introduced white or a secondary theme color");
            colored=colored || ((pixel>>16)&255)>18;
        }
        require(colored,"Primary theme animation is invisible");
    }
    SDL_DestroyTexture(transparent);
    auto bench=[&](bool enabled){animation.setEnabled(enabled);animation.select(true);const auto start=std::chrono::steady_clock::now();
        for(int i=0;i<600;++i){animation.update(.016f);animation.render(renderer,texture,source,destination,preview,effect,173,{195,0,25,255});}
        return std::chrono::duration<double,std::milli>(std::chrono::steady_clock::now()-start).count()/600;};
    std::cout<<"640x480 software-renderer draw ms: static="<<bench(false)<<" animated="<<bench(true)<<'\n';
    SDL_DestroyTexture(texture);SDL_DestroyRenderer(renderer);SDL_FreeSurface(screen);SDL_Quit();
    std::cout<<"Acquisition/idle, delta timing, fast selection, OFF parity, clipping and SDL state restoration passed\n";
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
