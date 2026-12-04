#pragma once
#include <functional>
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
    enum class Profile { Default, LastPlayed, Screenshots, Achievements, Diagnostic, Settings, About, Logs, Scripts, Files, Backup, Archive, Media, Tests, FreeGames, DemoScene, ContinuePlaying, Updates };
    static Profile profile(std::string_view name){
        constexpr std::string_view names[]={"default","last-played","screenshots","achievements","diagnostic","settings","about","logs","scripts","files","backup","archive","media","tests","free-games","demoscene","continue-playing","updates"};
        for(unsigned i=0;i<sizeof(names)/sizeof(*names);++i)if(names[i]==name)return static_cast<Profile>(i);
        return Profile::Default;
    }
    void setProfile(Profile value){profile_=value;}
    enum class Cue { Glitch, Scan, Detail };
    void setCue(std::function<void(Cue)> cue){cue_=std::move(cue);}
    void setStartGate(std::function<bool()> gate){canStart_=std::move(gate);}
    enum class State { Disabled, Acquire, Idle };
    struct Sample {float brightness=1,acquisition=1,scan=-1,glitch=-1,detail=-1;State state=State::Disabled;};
    void setAcquisitionDuration(float seconds){acquireSeconds_=seconds;}
    void setEnabled(bool enabled){if(enabled_==enabled)return;enabled_=enabled;restart();}
    void select(bool available){available_=available;restart();}
    void reset(){available_=false;restart();}
    bool active()const{return state_!=State::Disabled;}
    State state()const{return state_;}
    unsigned frameDelay()const{
        if(!active())return 0;
        // Breathing changes only a few 8-bit alpha levels per second. Keep
        // acquisition/scans at 60 FPS, and wait for input between slow breaths.
        return state_==State::Acquire || effect_!=Effect::None?16:50;
    }
    bool update(float deltaSeconds){
        if(!active() || !std::isfinite(deltaSeconds) || deltaSeconds<=0)return false;
        const float delta=std::min(deltaSeconds,0.1f);
        if(state_==State::Acquire){
            acquire_+=delta;
            if(acquire_>=acquireSeconds_){idle_=acquire_-acquireSeconds_;acquire_=acquireSeconds_;state_=State::Idle;}
        }else{
            idle_+=delta;
            untilEffect_-=delta;
            if(effect_!=Effect::None){
                effectElapsed_+=delta;
                if(effectElapsed_>=effectDuration())effect_=Effect::None;
            }
            if(untilEffect_<=0){
                if(maySkip_ && nextRandom()%3==0){
                    // A missed opportunity adds a pause, bounded by one skip.
                    maySkip_=false;
                    untilEffect_=3.f+(nextRandom()%2001)/1000.f;
                }else if(canStart_ && !canStart_()){
                    untilEffect_=.5f;
                }else{
                    effect_=chooseEffect();
                    effectElapsed_=0;
                    maySkip_=true;
                    untilEffect_=10.f+(nextRandom()%4001)/1000.f;
                    if(effect_==Effect::Glitch)glitchDirection_=(nextRandom()&1)?1:-1;
                    if(cue_)cue_(effect_==Effect::Scan?Cue::Scan:effect_==Effect::Glitch?Cue::Glitch:Cue::Detail);
                }
            }
        }
        if(idle_>=breathPeriod*1000)idle_=std::fmod(idle_,breathPeriod);
        return true;
    }
    Sample sample()const{
        Sample result;result.state=state_;
        if(state_==State::Acquire){result.acquisition=std::clamp(acquire_/acquireSeconds_,0.0f,1.0f);result.brightness=0.10f+0.90f*smooth(result.acquisition);}
        else if(state_==State::Idle){
            result.brightness=0.94f+0.06f*std::cos(idle_*tau/breathPeriod);
            if(effect_==Effect::Scan)result.scan=effectElapsed_/scanSeconds;
            if(effect_==Effect::Glitch)result.glitch=effectElapsed_/glitchSeconds;
            if(effect_==Effect::Detail)result.detail=effectElapsed_/detailSeconds;
        }
        return result;
    }
    // Uses the actual aspect-fitted destination and cached optical bounds. All
    // overlays intersect the existing clip and preview; SDL state is restored.
    bool render(SDL_Renderer* renderer,SDL_Texture* texture,const SDL_Rect& source,
                const SDL_Rect& destination,const SDL_Rect& preview,const SDL_Rect& effect,
                Uint8 opacity,SDL_Color accent,SDL_Color /*status*/=defaultThemeColors.active)const{
        if(!renderer || !texture || source.w<=0 || source.h<=0 || destination.w<=0 || destination.h<=0)return false;
        Restore restore(renderer,texture);SDL_Rect clip=preview;
        if(restore.clipped && !SDL_IntersectRect(&preview,&restore.clip,&clip))return true;
        if(clip.w<=0 || clip.h<=0)return true;
        SDL_RenderSetClipRect(renderer,&clip);SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_BLEND);
        if(!active())return SDL_RenderCopy(renderer,texture,&source,&destination)==0;
        const auto values=sample();SDL_SetTextureAlphaMod(texture,Uint8(std::lround(opacity*values.brightness)));
        bool good=true;
        SDL_Rect area{};if(!SDL_IntersectRect(&effect,&clip,&area))return SDL_RenderCopy(renderer,texture,&source,&destination)==0;
        const float phase=specialPhase();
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
        }else if(values.scan>=0){
            SDL_RenderSetClipRect(renderer,&area);
            // Additive light keeps bright wire strokes bright instead of darkening
            // them with a translucent dark-red rectangle. Two pixels at the
            // reference preview size remain readable on the physical display.
            const int scanThickness=std::clamp(preview.h/120,1,3);
            const int y=effect.y+int(values.scan*std::max(0,effect.h-scanThickness));
            // Su fondi scuri il colore viene normalizzato e aggiunto (resta
            // luminoso sui tratti chiari). Su fondi chiari l'additivo non puo'
            // scurire: si usa la mescolanza normale col colore del tema.
            // Inchiostro: il colore del tema, non normalizzato. Se e' troppo
            // vicino al fondo si schiarisce (stessa tinta) quanto basta.
            // UN SOLO comportamento per tutti i temi: il colore dell'animazione
            // e' esattamente quello passato dal tema (colors_.text), senza
            // normalizzazioni e senza additivo, con il tratto principale pieno.
            // Game Boy: verde scuro. Outrun: il suo inchiostro. Identico.
            SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
            for(int trail=2;trail>=0;--trail){
                SDL_SetRenderDrawColor(renderer,accent.r,accent.g,accent.b,Uint8(trail==0?255:trail==1?110:45));
                const SDL_Rect line{effect.x,y-trail*scanThickness,effect.w,scanThickness};SDL_RenderFillRect(renderer,&line);
            }
        }
        if(bandCount>0){
            // A brief TV tear, confined to the selected artwork. Three
            // displaced bands reverse once, without flashes or RGB separation.
            const int shift=std::clamp(preview.w/40,3,7);
            const int direction=glitchDirection_*(values.glitch<.5f?1:-1);
            SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_BLEND);SDL_SetTextureAlphaMod(texture,opacity);
            for(int band=0;band<bandCount;++band){
                SDL_RenderSetClipRect(renderer,&glitchBands[band]);
                SDL_Rect displaced=destination;displaced.x+=(band%2?-1:1)*direction*shift;
                good=SDL_RenderCopy(renderer,texture,&source,&displaced)==0 && good;
            }
        }
        // Profiles add only a few relative-coordinate primitives. They do not
        // assume where an object lives inside a flattened illustration.
        if(state_==State::Idle && phase>=0){
            SDL_RenderSetClipRect(renderer,&area);
            SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
            const int dot=std::clamp(preview.h/65,3,5),gap=dot*3;
            // A consistent corner HUD is easier to read than markers over
            // the dense central wire drawing; still clipped to visible bounds.
            const int x=effect.x+effect.w/16,y=effect.y+effect.h/32;
            const bool darkHud=(int(accent.r)+int(accent.g)+int(accent.b))/3<128;
            // Inchiostro scuro: colore pieno e mescolanza normale (scurisce).
            const SDL_Color light{accent.r,accent.g,accent.b,255};
            // Mescolanza normale per tutti: l'ADD schiariva ogni tinta e
            // rendeva le animazioni un colore che il tema non ha.
            SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
            // Su inchiostro scuro un trattino quasi trasparente non esiste:
            // alzo il minimo, cosi ogni elemento dell animazione si vede.
            const auto mark=[&](int left,int top,int width,int height,SDL_Color color,Uint8 alpha){
                const Uint8 eff=darkHud?Uint8(std::max<int>(alpha,140)):alpha;
                SDL_SetRenderDrawColor(renderer,color.r,color.g,color.b,Uint8(eff*opacity/255));
                const SDL_Rect rect{left,top,width,height};SDL_RenderFillRect(renderer,&rect);
            };
            // Su inchiostro scuro serve piu opacita perche il tema e chiaro.
            const Uint8 fade=Uint8((darkHud?255:210)*std::min(1.0f,std::sin(phase*3.14159265f)*2));
            switch(profile_){
            case Profile::Settings:{
                // Three tiny adjustment sliders, independent of the gear centre.
                SDL_SetRenderDrawColor(renderer,light.r,light.g,light.b,fade);
                for(int row=0;row<3;++row){const int sy=y+row*gap,length=gap*2;
                    SDL_RenderDrawLine(renderer,x,sy,x+length,sy);
                    const int knob=x+int((.5f+.35f*std::sin(phase*tau+row*1.7f))*length);
                    mark(knob-dot/2,sy-dot/2,dot,dot,light,fade);}
                break;
            }
            case Profile::Updates:{
                // Download arrow drops into a tray above a filling progress line.
                SDL_SetRenderDrawColor(renderer,light.r,light.g,light.b,fade);
                const int center=x+gap, tip=y+gap/2+int(phase*gap/2);
                SDL_RenderDrawLine(renderer,center,tip-gap/2,center,tip);
                SDL_RenderDrawLine(renderer,center,tip,center-dot,tip-dot);
                SDL_RenderDrawLine(renderer,center,tip,center+dot,tip-dot);
                const SDL_Rect tray{x,y+gap*2,gap*2,dot*2};
                SDL_RenderDrawRect(renderer,&tray);
                mark(x+1,y+gap*2+1,int(phase*(tray.w-2)),tray.h-2,light,fade);
                break;
            }
            case Profile::About:{
                // A small information bubble types two lines; no circle anchor.
                SDL_SetRenderDrawColor(renderer,light.r,light.g,light.b,fade);
                const SDL_Rect bubble{x,y,gap*3,gap*2};SDL_RenderDrawRect(renderer,&bubble);
                SDL_RenderDrawLine(renderer,x+gap/2,y+gap*2,x+gap/2,y+gap*2+dot);
                SDL_RenderDrawLine(renderer,x+gap/2,y+gap*2+dot,x+gap,y+gap*2);
                for(int row=0;row<2;++row){const int length=int(std::clamp(phase*3-row*.65f,0.f,1.f)*gap*(row?1.3f:2.f));
                    if(length>0)SDL_RenderDrawLine(renderer,x+dot,y+dot+row*gap/2,x+dot+length,y+dot+row*gap/2);}
                break;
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
            case Profile::Achievements:{
                // A simple radiant point: one centre and eight short rays.
                const int cx=x+gap,cy=y+gap;mark(cx-dot/2,cy-dot/2,dot,dot,light,fade);
                for(int ray=0;ray<8;++ray){const float angle=ray*tau/8;
                    const float pulse=.5f+.5f*std::sin(phase*tau-ray*.55f);
                    const float inner=dot*1.5f,outer=inner+dot*(.6f+.65f*pulse);
                    SDL_SetRenderDrawColor(renderer,light.r,light.g,light.b,Uint8(fade*(.45f+.55f*pulse)));
                    SDL_RenderDrawLine(renderer,cx+int(std::cos(angle)*inner),cy+int(std::sin(angle)*inner),cx+int(std::cos(angle)*outer),cy+int(std::sin(angle)*outer));}
                break;
            }
            case Profile::Logs:
                for(int i=0;i<3;++i)mark(x,y+i*gap-int(phase*gap),gap*(3-i),std::max(1,dot/2),light,fade);
                break;
            case Profile::Scripts:
                if(std::fmod(phase*2,.65f)<.40f)mark(x,y,gap*2,dot,light,210);break;
            case Profile::Files:{
                // A small outlined document slides into a folder. Draw the
                // folder lip last so the page is tucked behind it, not a stack
                // of bouncing blocks over the main illustration.
                const int x=std::max(effect.x,effect.x+effect.w-gap*3-dot);
                SDL_SetRenderDrawColor(renderer,light.r,light.g,light.b,fade);
                const int folderY=y+gap,folderW=gap*3,folderH=gap*2;
                const float travel=smooth(std::clamp(phase/.65f,0.f,1.f));
                const int pageX=x+gap/2,pageY=y-dot+int(travel*gap*2);
                const SDL_Rect pageClip{area.x,area.y,area.w,std::max(0,std::min(area.y+area.h,folderY+gap/2)-area.y)};
                if(pageClip.h>0){
                    SDL_RenderSetClipRect(renderer,&pageClip);
                    const SDL_Rect page{pageX,pageY,gap+dot,gap+dot};SDL_RenderDrawRect(renderer,&page);
                    for(int row=0;row<2;++row)SDL_RenderDrawLine(renderer,pageX+2,pageY+dot+row*dot,pageX+gap,pageY+dot+row*dot);
                }
                SDL_RenderSetClipRect(renderer,&area);
                SDL_SetRenderDrawColor(renderer,light.r,light.g,light.b,fade);
                SDL_RenderDrawLine(renderer,x,folderY,x,folderY+folderH);
                SDL_RenderDrawLine(renderer,x,folderY+folderH,x+folderW,folderY+folderH);
                SDL_RenderDrawLine(renderer,x+folderW,folderY+folderH,x+folderW,folderY+dot);
                SDL_RenderDrawLine(renderer,x+folderW,folderY+dot,x+gap+dot,folderY+dot);
                SDL_RenderDrawLine(renderer,x+gap+dot,folderY+dot,x+gap,folderY);
                SDL_RenderDrawLine(renderer,x+gap,folderY,x,folderY);
                const SDL_Rect front{x+dot,folderY+gap/2,folderW-dot,folderH-gap/2};SDL_RenderDrawRect(renderer,&front);
                break;
            }
            case Profile::Backup:{
                const float direction=(int(idle_/5.3f)%2)?phase:1-phase;
                mark(effect.x+effect.w/3+int(direction*effect.w/3),effect.y+effect.h/5,dot,dot,light,fade);
                break;
            }
            case Profile::Screenshots:{
                // Four focus brackets close in, hold for the shot, then fade.
                const int inset=-int(std::min(1.f,phase*3)*effect.w*.05f);
                const int left=effect.x+int(effect.w*.225f)-inset,right=effect.x+int(effect.w*.925f)+inset;
                const int top=effect.y+int(effect.h*.235f)-inset,bottom=effect.y+int(effect.h*.78f)+inset;
                const int length=std::max(5,effect.w/13);
                SDL_SetRenderDrawColor(renderer,light.r,light.g,light.b,fade);
                for(int corner=0;corner<4;++corner){const int x=corner&1?right:left,y=corner&2?bottom:top;
                    SDL_RenderDrawLine(renderer,x,y,x+(corner&1?-length:length),y);
                    SDL_RenderDrawLine(renderer,x,y,x,y+(corner&2?-length:length));}
                break;
            }
            case Profile::FreeGames:{
                // Three staggered rays on each side, below the printed rays.
                // Relative to optical ink bounds, never screen resolution.
                for(int ray=0;ray<3;++ray){
                    const float pulse=std::max(0.f,std::sin(phase*3.14159265f-ray*.25f));
                    SDL_SetRenderDrawColor(renderer,light.r,light.g,light.b,Uint8(fade*pulse));
                    for(int side:{-1,1}){
                        const int sx=effect.x+effect.w/2+side*int(effect.w*.44f);
                        const int sy=effect.y+int(effect.h*(.52f+ray*.045f));
                        const int length=std::max(3,int(effect.w*.07f*(.5f+.5f*pulse)));
                        SDL_RenderDrawLine(renderer,sx,sy,sx+side*length,sy+(ray-1)*std::max(1,length/3));
                    }
                }
                break;
            }
            case Profile::DemoScene:{
                // A twelve-edge wireframe cube turns inside the CRT screen.
                const float angle=phase*tau,cs=std::cos(angle),sn=std::sin(angle);
                SDL_Point vertices[8];const float size=std::min(effect.w,effect.h)*.095f;
                for(int i=0;i<8;++i){const float x=i&1?1.f:-1.f,y=i&2?1.f:-1.f,z=i&4?1.f:-1.f;
                    const float rx=x*cs+z*sn,rz=-x*sn+z*cs;
                    vertices[i]={effect.x+effect.w/2+int((rx+rz*.35f)*size),effect.y+effect.h/3+int((y+rz*.25f)*size)};}
                SDL_SetRenderDrawColor(renderer,light.r,light.g,light.b,Uint8(fade*.85f));
                for(int i=0;i<8;++i)for(int bit:{1,2,4})if(!(i&bit))SDL_RenderDrawLine(renderer,vertices[i].x,vertices[i].y,vertices[i|bit].x,vertices[i|bit].y);
                break;
            }
            case Profile::ContinuePlaying:{
                // Animate the existing ink rather than adding a floating HUD.
                // Gift: rising unwrap sheen; CRT: a restrained screen raster;
                // resume: a left-to-right illumination of the play symbol.
                SDL_Rect region=effect;
                if(profile_==Profile::DemoScene){region.x+=effect.w/5;region.y+=effect.h/12;region.w=effect.w*3/5;region.h=effect.h*2/5;}
                else if(profile_==Profile::ContinuePlaying){region.x+=effect.w/5;region.y+=effect.h/10;region.w=effect.w*3/5;region.h=effect.h/2;}
                else region.h=effect.h*3/4;
                SDL_Rect band=region;
                if(profile_==Profile::ContinuePlaying){band.w=std::max(2,region.w/5);band.x+=int(phase*(region.w+band.w))-band.w;}
                else{band.h=std::max(2,region.h/(profile_==Profile::DemoScene?12:5));
                    band.y+=int((profile_==Profile::FreeGames?1-phase:phase)*(region.h+band.h))-band.h;}
                SDL_Rect restricted{},clipped{};
                if(SDL_IntersectRect(&band,&region,&restricted) && SDL_IntersectRect(&restricted,&area,&clipped)){
                    // Mescolanza normale anche per la fascia che scorre: l ADD
                    // schiariva la tinta e Outrun non aveva il suo colore.
                    SDL_RenderSetClipRect(renderer,&clipped);SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_BLEND);
                    SDL_SetTextureAlphaMod(texture,Uint8(opacity*.80f*std::sin(phase*3.14159265f)));
                    good=SDL_RenderCopy(renderer,texture,&source,&destination)==0 && good;
                }
                break;
            }
            default:break;
            }
        }
        return good;
    }
private:
    static Uint32 initialSeed(){static Uint32 sequence=0;return SDL_GetTicks()^(sequence+=0x9e3779b9u);}
    Uint32 nextRandom(){random_^=random_<<13;random_^=random_>>17;random_^=random_<<5;return random_;}
    float specialPhase()const{
        return state_==State::Idle && effect_==Effect::Detail?effectElapsed_/detailSeconds:-1;
    }
    enum class Effect {None,Scan,Glitch,Detail};
    Effect chooseEffect(){
        const unsigned eligible=profile_==Profile::Default?0b011:0b111;
        remainingEffects_&=eligible;
        if(!remainingEffects_)remainingEffects_=eligible;
        unsigned count=0;
        for(unsigned i=0;i<3;++i)if(remainingEffects_&(1u<<i))++count;
        unsigned selected=nextRandom()%count;
        for(unsigned i=0;i<3;++i){
            const unsigned bit=1u<<i;
            if((remainingEffects_&bit) && selected--==0){
                remainingEffects_&=~bit;
                return static_cast<Effect>(i+1);
            }
        }
        return Effect::Scan;
    }
    float effectDuration()const{return effect_==Effect::Scan?scanSeconds:effect_==Effect::Glitch?glitchSeconds:detailSeconds;}
    // Match the corresponding default theme WAVs.
    static constexpr float glitchSeconds=.57f, scanSeconds=.55f, detailSeconds=.84f;
    static constexpr float breathPeriod=3.2f,tau=6.28318530718f;
    float acquireSeconds_=0.22f;
    static float smooth(float value){return value*value*(3-2*value);}
    void restart(){
        acquire_=idle_=effectElapsed_=0;effect_=Effect::None;
        state_=enabled_ && available_?State::Acquire:State::Disabled;
        if(active())untilEffect_=4.f+(nextRandom()%3001)/1000.f;
        remainingEffects_=0;
        maySkip_=false;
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
    std::function<void(Cue)> cue_;
    std::function<bool()> canStart_;
    float acquire_=0,idle_=0,effectElapsed_=0,untilEffect_=0;
    int glitchDirection_=1;
    Effect effect_=Effect::None;
    unsigned remainingEffects_=0;
    bool maySkip_=false;
    Uint32 random_;
};
