#pragma once
#include "model/ThemeOptions.h"
#include "ControlHints.h"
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
    bool active() const { return incoming_!=nullptr; }
    bool update(Uint32 now) {
        if (!active() || now-started_<duration) return false;
        clear(); return true;
    }
    template<class Change, class Draw>
    void start(SDL_Renderer* renderer, int width, int height, SystemTransition type,
               int direction, Change change, Draw draw) {
        clear();
        // Navigation always happens, including unsupported/low-memory renderers.
        if (type==SystemTransition::None || width<=0 || height<=ControlHints::height ||
            !SDL_RenderTargetSupported(renderer)) { change(); return; }
        outgoing_=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,width,height);
        incoming_=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,width,height);
        if (!outgoing_ || !incoming_) { clear();change();return; }
        SDL_Texture* previous=SDL_GetRenderTarget(renderer);
        Uint8 r,g,b,a;SDL_GetRenderDrawColor(renderer,&r,&g,&b,&a);
        const auto capture=[&](SDL_Texture* texture) {
            if (SDL_SetRenderTarget(renderer,texture)!=0) return false;
            SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);
            draw();return true;
        };
        const bool oldReady=capture(outgoing_);
        SDL_SetRenderTarget(renderer,previous);
        change();
        const bool newReady=oldReady && capture(incoming_);
        SDL_SetRenderTarget(renderer,previous);
        SDL_SetRenderDrawColor(renderer,r,g,b,a);
        if (!newReady) { clear();return; }
        SDL_SetTextureBlendMode(outgoing_,SDL_BLENDMODE_BLEND);
        SDL_SetTextureBlendMode(incoming_,SDL_BLENDMODE_BLEND);
        width_=width;height_=height;type_=type;direction_=direction<0?-1:1;
        started_=SDL_GetTicks(); // Disk/cache work is finished before timing starts.
    }
    bool render(SDL_Renderer* renderer,int width,int height,Uint32 now) {
        if (!active()) return false;
        if (width!=width_ || height!=height_ || now-started_>=duration) { clear();return false; }
        const float progress=(now-started_)/static_cast<float>(duration);
        const float remaining=1.0f-progress;
        const float eased=1.0f-remaining*remaining*remaining;
        // Capture includes only the game view. Shell tabs/footer are drawn later.
        SDL_Rect oldClip{};SDL_RenderGetClipRect(renderer,&oldClip);
        const bool clipped=SDL_RenderIsClipEnabled(renderer);
        SDL_Rect area{0,0,width,height-ControlHints::height};
        SDL_RenderSetClipRect(renderer,&area);
        SDL_Rect outgoing{0,0,width,height},incoming=outgoing;
        if (type_==SystemTransition::Slide) {
            outgoing.x=static_cast<int>(direction_*width*eased);
            incoming.x=outgoing.x-direction_*width;
            SDL_RenderCopy(renderer,outgoing_,nullptr,&outgoing);
            SDL_RenderCopy(renderer,incoming_,nullptr,&incoming);
        } else {
            SDL_RenderCopy(renderer,outgoing_,nullptr,&outgoing);
            SDL_SetTextureAlphaMod(incoming_,static_cast<Uint8>(255*eased));
            SDL_RenderCopy(renderer,incoming_,nullptr,&incoming);
        }
        SDL_RenderSetClipRect(renderer,clipped?&oldClip:nullptr);
        return true;
    }
    static constexpr Uint32 duration=280;
private:
    SDL_Texture *outgoing_=nullptr,*incoming_=nullptr;
    int width_=0,height_=0,direction_=1;
    Uint32 started_=0;
    SystemTransition type_=SystemTransition::None;
};
