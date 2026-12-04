#pragma once
#include "model/ThemeOptions.h"
#include "ControlHints.h"
#include "ThemeColors.h"
#include <SDL.h>
#include <algorithm>

// Two short-lived GPU snapshots; no readback, animation worker or live-page copy.
class GameListTransition {
public:
    ~GameListTransition() { clear(); }
    GameListTransition() = default;
    GameListTransition(const GameListTransition&) = delete;
    GameListTransition& operator=(const GameListTransition&) = delete;
    void clear() {
        SDL_DestroyTexture(outgoing_); SDL_DestroyTexture(incoming_);
        outgoing_=incoming_=nullptr;
    }
    void setThemeColors(const ThemeColors& colors){clear();background_=colors.background;}
    void setAnimationLevel(AnimationLevel level){level_=level;polished_=true;clear();}
    bool active() const { return incoming_!=nullptr; }
    bool update(Uint32 now) {
        if (!active() || now-started_<durationMs_) return false;
        clear(); return true;
    }
    template<class Change, class Draw>
    void start(SDL_Renderer* renderer, int width, int height, SystemTransition type,
               int direction, Change change, Draw draw, int contentTop=0, bool transparent=false) {
        const auto navigationNow=SDL_GetTicks();
        const bool rapid=polished_ && navigated_ && navigationNow-lastNavigation_<180;
        lastNavigation_=navigationNow;navigated_=true;
        clear();
        durationMs_=polished_?(level_==AnimationLevel::Reduced?170:210):duration;
        if(polished_ && (level_==AnimationLevel::Off || rapid)){change();return;}
        // Navigation always happens, including unsupported/low-memory renderers.
        if (type==SystemTransition::None || width<=0 || height<=ControlHints::height ||
            !SDL_RenderTargetSupported(renderer)) { change(); return; }
        outgoing_=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,width,height);
        incoming_=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,width,height);
        if (!outgoing_ || !incoming_) { clear();change();return; }
        RenderState state(renderer);
        const auto capture=[&](SDL_Texture* texture) {
            if (SDL_SetRenderTarget(renderer,texture)!=0) return false;
            SDL_RenderSetViewport(renderer,nullptr);
            SDL_RenderSetScale(renderer,1,1);
            SDL_RenderSetClipRect(renderer,nullptr);
            const auto color=background_;
            SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_NONE);
            // Transparent tab snapshots leave the live theme background visible.
            SDL_SetRenderDrawColor(renderer,transparent?0:color.r,transparent?0:color.g,transparent?0:color.b,transparent?0:255);
            SDL_RenderClear(renderer);
            draw();return true;
        };
        const bool oldReady=capture(outgoing_);
        state.restore();
        change();
        const bool newReady=oldReady && capture(incoming_);
        state.restore();
        if (!newReady) { clear();return; }
#if SDL_VERSION_ATLEAST(2,0,10)
        // Submit the complete snapshots, including cold artwork uploads, before
        // the animation clock starts. No GPU readback or glFinish is required.
        SDL_RenderFlush(renderer);
#endif
        SDL_SetTextureBlendMode(outgoing_,SDL_BLENDMODE_BLEND);
        SDL_SetTextureBlendMode(incoming_,SDL_BLENDMODE_BLEND);
        width_=width;height_=height;contentTop_=std::clamp(contentTop,0,height-ControlHints::height-1);type_=type;direction_=direction<0?-1:1;
        transparent_=transparent;
        started_=SDL_GetTicks(); // Disk/cache work is finished before timing starts.
    }
    bool render(SDL_Renderer* renderer,int width,int height,Uint32 now) {
        if (!active()) return false;
        if (width!=width_ || height!=height_ || now-started_>=durationMs_) { clear();return false; }
        const float progress=(now-started_)/static_cast<float>(durationMs_);
        const float remaining=1.0f-progress;
        const float eased=1.0f-remaining*remaining*remaining;
        // Capture includes only the game view. Shell tabs/footer are drawn later.
        SDL_Rect oldClip{};SDL_RenderGetClipRect(renderer,&oldClip);
        const bool clipped=SDL_RenderIsClipEnabled(renderer);
        SDL_Rect area{0,contentTop_,width,height-ControlHints::height-contentTop_};
        SDL_RenderSetClipRect(renderer,&area);
        SDL_Rect outgoing=area,incoming=area;
        if(polished_ && (type_!=SystemTransition::Rotate || level_==AnimationLevel::Reduced)){
            const int distance=level_==AnimationLevel::Full && type_==SystemTransition::Slide?std::clamp(width/24,20,30):0;
            outgoing.x=direction_*int(distance*eased);incoming.x=-direction_*int(distance*(1-eased));
            SDL_SetTextureBlendMode(outgoing_,SDL_BLENDMODE_BLEND);SDL_SetTextureBlendMode(incoming_,SDL_BLENDMODE_BLEND);
            SDL_SetTextureAlphaMod(outgoing_,static_cast<Uint8>(255*(1-eased)));SDL_SetTextureAlphaMod(incoming_,static_cast<Uint8>(255*eased));
            SDL_RenderCopy(renderer,outgoing_,&area,&outgoing);SDL_RenderCopy(renderer,incoming_,&area,&incoming);
        }else if (type_==SystemTransition::Slide) {
            SDL_SetTextureBlendMode(outgoing_,transparent_?SDL_BLENDMODE_BLEND:SDL_BLENDMODE_NONE);
            SDL_SetTextureBlendMode(incoming_,transparent_?SDL_BLENDMODE_BLEND:SDL_BLENDMODE_NONE);
            outgoing.x=static_cast<int>(direction_*width*eased);
            incoming.x=outgoing.x-direction_*width;
            SDL_RenderCopy(renderer,outgoing_,&area,&outgoing);
            SDL_RenderCopy(renderer,incoming_,&area,&incoming);
        } else {
            // Fade through the theme background, rather than showing the old
            // page through a dim/transparent incoming cover and its bright case.
            const bool entering=progress>=.5f;
            const float phase=entering?(progress-.5f)*2:progress*2;
            const float left=1-phase,amount=1-left*left*left;
            auto* texture=entering?incoming_:outgoing_;
            SDL_SetTextureBlendMode(texture,SDL_BLENDMODE_BLEND);
            SDL_SetTextureAlphaMod(texture,static_cast<Uint8>(255*(entering?amount:1-amount)));
            if(type_==SystemTransition::Rotate)
                SDL_RenderCopyEx(renderer,texture,&area,&area,direction_*12.0*(entering?-(1-amount):amount),nullptr,SDL_FLIP_NONE);
            else SDL_RenderCopy(renderer,texture,&area,&area);
        }
        SDL_RenderSetClipRect(renderer,clipped?&oldClip:nullptr);
        return true;
    }
    static constexpr Uint32 duration=280;
public:
    struct RenderState {
        SDL_Renderer* renderer;
        SDL_Texture* target;
        SDL_Rect viewport{},clip{};
        bool clipped;
        float scaleX=1,scaleY=1;
        SDL_BlendMode blend=SDL_BLENDMODE_NONE;
        Uint8 r=0,g=0,b=0,a=255;
        explicit RenderState(SDL_Renderer* value):renderer(value),target(SDL_GetRenderTarget(value)),clipped(SDL_RenderIsClipEnabled(value)){
            SDL_RenderGetScale(value,&scaleX,&scaleY);
            // Preserve physical rectangles: querying a fractional-scale viewport
            // in logical coordinates can truncate and drift on restoration.
            SDL_RenderSetScale(value,1,1);
            SDL_RenderGetViewport(value,&viewport);SDL_RenderGetClipRect(value,&clip);
            SDL_RenderSetScale(value,scaleX,scaleY);
            SDL_GetRenderDrawBlendMode(value,&blend);SDL_GetRenderDrawColor(value,&r,&g,&b,&a);
        }
        void restore()const{
            SDL_SetRenderTarget(renderer,target);SDL_RenderSetScale(renderer,1,1);
            SDL_RenderSetViewport(renderer,&viewport);SDL_RenderSetClipRect(renderer,clipped?&clip:nullptr);
            SDL_RenderSetScale(renderer,scaleX,scaleY);
            SDL_SetRenderDrawBlendMode(renderer,blend);SDL_SetRenderDrawColor(renderer,r,g,b,a);
        }
        ~RenderState(){restore();}
    };
private:
    AnimationLevel level_=AnimationLevel::Full;bool polished_=false,navigated_=false;Uint32 lastNavigation_=0,durationMs_=duration;
    SDL_Color background_=defaultThemeColors.background;
    SDL_Texture *outgoing_=nullptr,*incoming_=nullptr;
    int width_=0,height_=0,direction_=1,contentTop_=0;
    bool transparent_=false;
    Uint32 started_=0;
    SystemTransition type_=SystemTransition::None;
};
