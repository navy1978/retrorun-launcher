#pragma once
#include <SDL.h>
#include "ThemeColors.h"
#include <algorithm>
#include <cmath>
#include <string_view>

// Presentation-only state: one selected cached texture, no ownership, allocation,
// decoding, polling, timers or threads. The application supplies visible delta time.
class ArtworkAnimator {
public:
    explicit ArtworkAnimator(Uint32 seed=initialSeed()):random_(seed?seed:1){}
    enum class Profile { Default, LastPlayed, Screenshots, Achievements, Diagnostic, Settings, About, Logs, Scripts, Files, Backup, Archive, Media, Tests };
    static Profile profile(std::string_view name){
        constexpr std::string_view names[]={"default","last-played","screenshots","achievements","diagnostic","settings","about","logs","scripts","files","backup","archive","media","tests"};
        for(unsigned i=0;i<sizeof(names)/sizeof(*names);++i)if(names[i]==name)return static_cast<Profile>(i);
        return Profile::Default;
    }
    void setProfile(Profile value){profile_=value;}
    enum class State { Disabled, Acquire, Idle };
    struct Sample {float brightness=1,acquisition=1,scan=-1,glitch=-1;State state=State::Disabled;};
    void setEnabled(bool enabled){if(enabled_==enabled)return;enabled_=enabled;restart();}
    void select(bool available){available_=available;restart();}
    void reset(){available_=false;restart();}
    bool active()const{return state_!=State::Disabled;}
    State state()const{return state_;}
    unsigned frameDelay()const{
        if(!active())return 0;
        // Breathing changes only a few 8-bit alpha levels per second. Keep
        // acquisition/scans at 60 FPS, and wait for input between slow breaths.
        return state_==State::Acquire || sample().scan>=0 || glitchLeft_>0 || specialPhase()>=0?16:50;
    }
    bool update(float deltaSeconds){
        if(!active() || !std::isfinite(deltaSeconds) || deltaSeconds<=0)return false;
        const float delta=std::min(deltaSeconds,0.1f);
        if(state_==State::Acquire){
            acquire_+=delta;
            if(acquire_>=acquireSeconds){idle_=acquire_-acquireSeconds;scanClock_=idle_;acquire_=acquireSeconds;state_=State::Idle;}
        }else{
            idle_+=delta;scanClock_+=delta;
            if(scanClock_>=scanPeriod){scanClock_-=scanPeriod;scanAllowed_=(nextRandom()&1)!=0;}
            glitchLeft_=std::max(0.0f,glitchLeft_-delta);glitchWait_-=delta;
            if(glitchWait_<=0){
                glitchLeft_=.18f;glitchBand_=.15f+(nextRandom()%6001)/10000.f;
                glitchDirection_=(nextRandom()&1)?1:-1;
                glitchWait_=10.f+(nextRandom()%12001)/1000.f;
            }
        }
        // Keep precision even if a device remains on the same item for days.
        if(idle_>=scanPeriod*breathPeriod*5.3f*100)idle_=std::fmod(idle_,scanPeriod*breathPeriod*5.3f*100);
        return true;
    }
    Sample sample()const{
        Sample result;result.state=state_;
        if(state_==State::Acquire){result.acquisition=std::clamp(acquire_/acquireSeconds,0.0f,1.0f);result.brightness=0.10f+0.90f*smooth(result.acquisition);}
        else if(state_==State::Idle){
            result.brightness=0.94f+0.06f*std::cos(idle_*tau/breathPeriod);
            if(scanAllowed_ && scanClock_>=scanPause)result.scan=(scanClock_-scanPause)/scanSeconds;
            if(glitchLeft_>0)result.glitch=glitchBand_;
        }
        return result;
    }
    // Uses the actual aspect-fitted destination and cached optical bounds. All
    // overlays intersect the existing clip and preview; SDL state is restored.
    bool render(SDL_Renderer* renderer,SDL_Texture* texture,const SDL_Rect& source,
                const SDL_Rect& destination,const SDL_Rect& preview,const SDL_Rect& effect,
                Uint8 opacity,SDL_Color accent,SDL_Color status=defaultThemeColors.active)const{
        if(!renderer || !texture || source.w<=0 || source.h<=0 || destination.w<=0 || destination.h<=0)return false;
        if(!active())return SDL_RenderCopy(renderer,texture,&source,&destination)==0;
        Restore restore(renderer,texture);SDL_Rect clip=preview;
        if(restore.clipped && !SDL_IntersectRect(&preview,&restore.clip,&clip))return true;
        if(clip.w<=0 || clip.h<=0)return true;
        SDL_RenderSetClipRect(renderer,&clip);SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_BLEND);
        const auto values=sample();SDL_SetTextureAlphaMod(texture,Uint8(std::lround(opacity*values.brightness)));
        bool good=true;
        SDL_Rect area{};if(!SDL_IntersectRect(&effect,&clip,&area))return SDL_RenderCopy(renderer,texture,&source,&destination)==0;
        // During a disturbance draw the original in segments, leaving only the
        // displaced bands to be drawn later. This produces a real tear instead
        // of an almost invisible ghost over an unchanged image.
        SDL_Rect glitchBands[3];int bandCount=0;
        if(values.glitch>=0){
            const int height=std::clamp(preview.h/28,5,12);
            for(int band=0;band<3;++band){
                SDL_Rect strip{effect.x,effect.y+int(effect.h*(.12f+band*.24f+values.glitch*.1f)),effect.w,height},clipped{};
                if(SDL_IntersectRect(&strip,&area,&clipped))glitchBands[bandCount++]=clipped;
            }
        }
        int top=clip.y;
        for(int band=0;band<bandCount;++band){
            SDL_Rect segment{clip.x,top,clip.w,glitchBands[band].y-top};
            if(segment.h>0){SDL_RenderSetClipRect(renderer,&segment);good=SDL_RenderCopy(renderer,texture,&source,&destination)==0 && good;}
            const auto& strip=glitchBands[band];
            const SDL_Rect sides[]={{clip.x,strip.y,strip.x-clip.x,strip.h},
                {strip.x+strip.w,strip.y,clip.x+clip.w-strip.x-strip.w,strip.h}};
            for(const auto& side:sides)if(side.w>0){SDL_RenderSetClipRect(renderer,&side);good=SDL_RenderCopy(renderer,texture,&source,&destination)==0 && good;}
            top=strip.y+strip.h;
        }
        SDL_Rect remaining{clip.x,top,clip.w,clip.y+clip.h-top};
        if(remaining.h>0){SDL_RenderSetClipRect(renderer,&remaining);good=SDL_RenderCopy(renderer,texture,&source,&destination)==0 && good;}
        SDL_RenderSetClipRect(renderer,&clip);
        SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
        const int thickness=std::max(1,std::min(2,preview.h/180));
        if(state_==State::Acquire){
            // Three broad, smoothly revealed bands. No noise, jitter, RGB split
            // or queued transitions; at most three extra copies for 220 ms.
            for(int band=0;band<3;++band){
                const float reveal=smooth(std::clamp((values.acquisition-0.25f-band*0.07f)/0.55f,0.0f,1.0f));
                const int top=effect.y+effect.h*band/3,bottom=effect.y+effect.h*(band+1)/3;
                SDL_Rect strip{effect.x,top,effect.w,int((bottom-top)*reveal)};SDL_Rect clipped{};
                if(strip.h>0 && SDL_IntersectRect(&strip,&clip,&clipped)){
                    SDL_RenderSetClipRect(renderer,&clipped);SDL_SetTextureAlphaMod(texture,Uint8(opacity*0.24f*reveal));
                    good=SDL_RenderCopy(renderer,texture,&source,&destination)==0 && good;
                }
            }
            SDL_RenderSetClipRect(renderer,&area);
            const float line=std::clamp(1-std::abs(values.acquisition-0.32f)/0.20f,0.0f,1.0f);
            SDL_SetRenderDrawColor(renderer,accent.r,accent.g,accent.b,Uint8(72*line));
            const SDL_Rect center{effect.x,effect.y+effect.h/2,effect.w,thickness};SDL_RenderFillRect(renderer,&center);
        }else if(values.scan>=0 && values.glitch<0){
            SDL_RenderSetClipRect(renderer,&area);
            // Additive light keeps bright wire strokes bright instead of darkening
            // them with a translucent dark-red rectangle. Two pixels at the
            // reference preview size remain readable on the physical display.
            const int scanThickness=std::clamp(preview.h/120,1,3);
            const int y=effect.y+int(values.scan*std::max(0,effect.h-scanThickness));
            const int peak=std::max({int(accent.r),int(accent.g),int(accent.b),1});
            const Uint8 red=accent.r*255/peak,green=accent.g*255/peak,blue=accent.b*255/peak;
            SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_ADD);
            for(int trail=2;trail>=0;--trail){
                SDL_SetRenderDrawColor(renderer,red,green,blue,Uint8(trail==0?112:trail==1?28:12));
                const SDL_Rect line{effect.x,y-trail*scanThickness,effect.w,scanThickness};SDL_RenderFillRect(renderer,&line);
            }
        }
        // Profiles add only a few relative-coordinate primitives. They do not
        // assume where an object lives inside a flattened illustration.
        const float phase=specialPhase();
        if(state_==State::Idle && phase>=0 && values.glitch<0){
            SDL_RenderSetClipRect(renderer,&area);
            SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
            const int dot=std::clamp(preview.h/65,3,5),gap=dot*3;
            // A consistent corner HUD is easier to read than markers over
            // the dense central wire drawing; still clipped to visible bounds.
            const int x=effect.x+effect.w/16,y=effect.y+effect.h/32;
            const int peak=std::max({int(accent.r),int(accent.g),int(accent.b),1});
            const SDL_Color light{Uint8(accent.r*255/peak),Uint8(accent.g*255/peak),Uint8(accent.b*255/peak),255};
            SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_ADD);
            const auto mark=[&](int left,int top,int width,int height,SDL_Color color,Uint8 alpha){
                SDL_SetRenderDrawColor(renderer,color.r,color.g,color.b,Uint8(alpha*opacity/255));
                const SDL_Rect rect{left,top,width,height};SDL_RenderFillRect(renderer,&rect);
            };
            const Uint8 fade=Uint8(210*std::min(1.0f,std::sin(phase*3.14159265f)*2));
            switch(profile_){
            case Profile::Settings:{
                // Reflect across the existing illustration, without a second
                // miniature gear or any manipulation of objects inside the PNG.
                const int width=std::max(2,effect.w/5);
                SDL_Rect sheen{effect.x-width+int(phase*(effect.w+width)),effect.y,width,effect.h},clipped{};
                if(SDL_IntersectRect(&sheen,&area,&clipped)){
                    SDL_RenderSetClipRect(renderer,&clipped);SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_ADD);
                    SDL_SetTextureAlphaMod(texture,Uint8(opacity*.28f*std::sin(phase*3.14159265f)));
                    good=SDL_RenderCopy(renderer,texture,&source,&destination)==0 && good;
                }
                break;
            }
            case Profile::About:{
                const float pulse=std::pow(std::sin(phase*tau),2);
                SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_ADD);SDL_SetTextureAlphaMod(texture,Uint8(opacity*.18f*pulse));
                good=SDL_RenderCopy(renderer,texture,&source,&destination)==0 && good;break;
            }
            case Profile::LastPlayed:{
                // A short history sweep in the same compact HUD area.
                const int radius=gap;
                SDL_SetRenderDrawColor(renderer,light.r,light.g,light.b,fade);
                for(int i=0;i<12;++i){
                    const float a=(i/12.f+phase*.2f)*tau;
                    const float b=a+.25f;
                    SDL_RenderDrawLine(renderer,x+radius+int(std::cos(a)*radius),y+radius+int(std::sin(a)*radius),
                        x+radius+int(std::cos(b)*radius),y+radius+int(std::sin(b)*radius));
                }
                break;
            }
            case Profile::Archive:
                for(int i=0;i<3;++i){
                    mark(x+i*gap*2,y,dot,dot*3,light,fade/2);
                    mark(x+int(phase*gap*4),y+gap*2,dot,dot,light,fade);
                }
                break;
            case Profile::Media:
                for(int i=0;i<4;++i){
                    const int height=dot+int((.5f+.5f*std::sin(phase*tau*2+i))*gap*2);
                    mark(x+i*gap,y+gap*2-height,dot,height,light,fade);
                }
                break;
            case Profile::Tests:
                for(int i=0;i<3;++i){
                    mark(x,y+i*gap,dot,dot,light,phase>i*.25f?fade:24);
                    mark(x+gap,y+i*gap,gap*2,std::max(1,dot/2),light,phase>i*.25f?fade:24);
                }
                break;
            case Profile::Diagnostic:
                for(int i=0;i<4;++i)mark(x+i*gap,y,dot,dot,light,phase>i*.18f?fade:24);
                break;
            case Profile::Achievements:
                mark(x,y,dot,dot,status,fade);mark(x+gap,y-gap,dot,dot,status,fade/2);break;
            case Profile::Logs:
                for(int i=0;i<3;++i)mark(x,y+i*gap-int(phase*gap),gap*(3-i),std::max(1,dot/2),light,fade);
                break;
            case Profile::Scripts:
                if(std::fmod(phase*2,.65f)<.40f)mark(x,y,gap*2,dot,light,210);break;
            case Profile::Files:
                for(int i=0;i<3;++i)mark(x+i*gap,y+i*gap-int(std::sin(phase*3.14159265f)*dot),dot*2,dot*3,light,fade);
                break;
            case Profile::Backup:{
                const float direction=(int(idle_/5.3f)%2)?phase:1-phase;
                mark(effect.x+effect.w/3+int(direction*effect.w/3),effect.y+effect.h/5,dot,dot,light,fade);
                break;
            }
            case Profile::Screenshots:
                // Brief local exposure lift, never a screen flash.
                if(phase<.08f){SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_ADD);SDL_SetTextureAlphaMod(texture,Uint8(opacity*.06f));
                    good=SDL_RenderCopy(renderer,texture,&source,&destination)==0 && good;}
                break;
            default:break;
            }
        }
        if(bandCount>0){
            // A rare 180-ms TV tear, confined to the selected artwork. Three
            // displaced bands reverse once, without flashes or RGB separation.
            const int shift=std::clamp(preview.w/40,3,7);
            const int direction=glitchDirection_*(glitchLeft_>.09f?1:-1);
            SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_BLEND);SDL_SetTextureAlphaMod(texture,opacity);
            for(int band=0;band<bandCount;++band){
                SDL_RenderSetClipRect(renderer,&glitchBands[band]);
                SDL_Rect displaced=destination;displaced.x+=(band%2?-1:1)*direction*shift;
                good=SDL_RenderCopy(renderer,texture,&source,&displaced)==0 && good;
            }
        }
        return good;
    }
private:
    static Uint32 initialSeed(){static Uint32 sequence=0;return SDL_GetTicks()^(sequence+=0x9e3779b9u);}
    Uint32 nextRandom(){random_^=random_<<13;random_^=random_>>17;random_^=random_<<5;return random_;}
    float specialPhase()const{
        if(state_!=State::Idle || profile_==Profile::Default)return -1;
        const float phase=std::fmod(idle_+static_cast<int>(profile_)*.17f,5.3f);
        return phase>=3.3f?(phase-3.3f)/2.0f:-1;
    }
    static constexpr float acquireSeconds=0.22f,breathPeriod=3.2f,scanPeriod=6.5f,scanSeconds=0.9f,scanPause=scanPeriod-scanSeconds,tau=6.28318530718f;
    static float smooth(float value){return value*value*(3-2*value);}
    void restart(){
        acquire_=idle_=scanClock_=glitchLeft_=0;state_=enabled_ && available_?State::Acquire:State::Disabled;
        if(active()){scanAllowed_=(nextRandom()&1)!=0;glitchWait_=10.f+(nextRandom()%12001)/1000.f;}
    }
    struct Restore {
        SDL_Renderer* renderer;SDL_Texture* texture;SDL_Rect clip{};bool clipped;
        SDL_BlendMode drawBlend=SDL_BLENDMODE_NONE,textureBlend=SDL_BLENDMODE_NONE;
        Uint8 r=0,g=0,b=0,a=0,alpha=255,tr=255,tg=255,tb=255;
        Restore(SDL_Renderer* output,SDL_Texture* image):renderer(output),texture(image),clipped(SDL_RenderIsClipEnabled(output)){
            SDL_RenderGetClipRect(renderer,&clip);SDL_GetRenderDrawBlendMode(renderer,&drawBlend);SDL_GetRenderDrawColor(renderer,&r,&g,&b,&a);
            SDL_GetTextureAlphaMod(texture,&alpha);SDL_GetTextureColorMod(texture,&tr,&tg,&tb);SDL_GetTextureBlendMode(texture,&textureBlend);
        }
        ~Restore(){SDL_RenderSetClipRect(renderer,clipped?&clip:nullptr);SDL_SetRenderDrawBlendMode(renderer,drawBlend);SDL_SetRenderDrawColor(renderer,r,g,b,a);
            SDL_SetTextureAlphaMod(texture,alpha);SDL_SetTextureColorMod(texture,tr,tg,tb);SDL_SetTextureBlendMode(texture,textureBlend);}
    };
    Profile profile_=Profile::Default;
    bool enabled_=false,available_=false;
    State state_=State::Disabled;
    float acquire_=0,idle_=0,scanClock_=0,glitchWait_=0,glitchLeft_=0,glitchBand_=0;
    bool scanAllowed_=false;
    int glitchDirection_=1;
    Uint32 random_;
};
