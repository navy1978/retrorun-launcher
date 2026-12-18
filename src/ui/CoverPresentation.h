#pragma once
#include "UiViewport.h"
#include "FramedImage.h"
#include "GameListTransition.h"
#include "SelectionMotion.h"
#include <cstdint>

// Two small reusable SDL targets, prepared only on cover/layout events. No
// readback, filesystem access, uploads or allocation in draw(). Stable frames
// use the normal FramedImage path, preserving live cover reflections.
class CoverPresentation {
    // Accento del tema per le animazioni dell'artwork.
    SDL_Color accent_=defaultThemeColors.focus;

public:
    void setAccent(SDL_Color accent){accent_=accent;}
    ~CoverPresentation(){clear();}
    void clear(){SDL_DestroyTexture(current_);SDL_DestroyTexture(old_);current_=old_=nullptr;valid_=false;moving_=false;revision_=0;}
    bool active(Uint32 now)const{return moving_ && now-start_<(direction_?560:170);}
    Uint8 metadataAlpha(Uint32 now)const{return active(now)?static_cast<Uint8>(255*SelectionMotion::ease(now,start_,140)):255;}
    std::size_t bytes()const{return current_?std::size_t(width_)*height_*8:0;}
    SDL_Rect displayed(SDL_Rect bounds)const{return {bounds.x+displayed_.x,bounds.y+displayed_.y,displayed_.w,displayed_.h};}
    void prepare(SDL_Renderer* renderer,FramedImage& frame,SDL_Texture* source,bool synthetic,
                 SDL_Rect bounds,TTF_Font* font,SDL_Point reference,std::uint64_t revision,
                 AnimationLevel level,bool animate,SDL_Color background,Uint32 now,int direction=0){
        if(level==AnimationLevel::Off){clear();return;}
        if(revision_==revision && bounds.w==boundsWidth_ && bounds.h==boundsHeight_)return;
        const bool resized=bounds.w!=boundsWidth_ || bounds.h!=boundsHeight_;
        if(resized)clear();
        if(!SDL_RenderTargetSupported(renderer) || bounds.w<=0 || bounds.h<=0){clear();return;}
        boundsWidth_=bounds.w;boundsHeight_=bounds.h;
        const int canvasWidth=bounds.w+2*borderPadding,canvasHeight=bounds.h+2*borderPadding;
        const float factor=std::min(1.f,512.f/std::max(canvasWidth,canvasHeight));
        width_=std::max(1,int(canvasWidth*factor));height_=std::max(1,int(canvasHeight*factor));
        if(!current_){
            current_=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,width_,height_);
            old_=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_RGBA8888,SDL_TEXTUREACCESS_TARGET,width_,height_);
            if(!current_ || !old_){clear();return;}
        }
        const bool fade=valid_ && animate && !resized;
        if(fade)std::swap(old_,current_);
        int outputWidth=0,outputHeight=0;getUiViewportSize(renderer,&outputWidth,&outputHeight);
        GameListTransition::RenderState restore(renderer);
        if(SDL_SetRenderTarget(renderer,current_)){clear();return;}
        SDL_RenderSetScale(renderer,1,1);SDL_RenderSetViewport(renderer,nullptr);SDL_RenderSetClipRect(renderer,nullptr);
        SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_NONE);SDL_SetRenderDrawColor(renderer,background.r,background.g,background.b,background.a);SDL_RenderClear(renderer);
        SDL_RenderSetScale(renderer,float(width_)/canvasWidth,float(height_)/canvasHeight);
        displayed_=frame.draw(renderer,source,{borderPadding,borderPadding,bounds.w,bounds.h},font,reference,synthetic,outputHeight,accent_);
        displayed_.x-=borderPadding;displayed_.y-=borderPadding;
        restore.restore();
        SDL_SetTextureBlendMode(current_,SDL_BLENDMODE_BLEND);SDL_SetTextureBlendMode(old_,SDL_BLENDMODE_BLEND);
        valid_=true;revision_=revision;moving_=fade;start_=now;direction_=direction;
    }
    void drawWhileLoading(SDL_Renderer* renderer,SDL_Rect bounds)const{
        if(!valid_ || bounds.w!=boundsWidth_ || bounds.h!=boundsHeight_)return;
        const SDL_Rect canvas{bounds.x-borderPadding,bounds.y-borderPadding,bounds.w+2*borderPadding,bounds.h+2*borderPadding};
        SDL_RenderCopy(renderer,current_,nullptr,&canvas);
    }
    bool draw(SDL_Renderer* renderer,SDL_Rect bounds,Uint32 now){
        if(!active(now))return false;
        const float blend=SelectionMotion::ease(now,start_,170);
        const SDL_Rect canvas{bounds.x-borderPadding,bounds.y-borderPadding,bounds.w+2*borderPadding,bounds.h+2*borderPadding};
        SDL_Rect previous{},clip=canvas;const bool clipped=SDL_RenderIsClipEnabled(renderer);SDL_RenderGetClipRect(renderer,&previous);
        if(clipped && !SDL_IntersectRect(&clip,&previous,&clip))return true;
        SDL_RenderSetClipRect(renderer,&clip);
        if(direction_){
            const float tail=float(now-start_)/560-1;
            const float progress=1+1.68f*tail*tail*tail+.68f*tail*tail;
            const int offset=direction_*int(std::lround(canvas.h*progress));
            SDL_Rect outgoing=canvas,incoming=canvas;
            outgoing.y-=offset;
            incoming.y+=direction_*canvas.h-offset;
            SDL_RenderCopy(renderer,old_,nullptr,&outgoing);
            SDL_RenderCopy(renderer,current_,nullptr,&incoming);
            SDL_RenderSetClipRect(renderer,clipped?&previous:nullptr);
            return true;
        }
        SDL_SetTextureAlphaMod(old_,static_cast<Uint8>(255*(1-blend)));SDL_RenderCopy(renderer,old_,nullptr,&canvas);
        const auto incoming=canvas;
        SDL_SetTextureAlphaMod(current_,static_cast<Uint8>(255*blend));SDL_RenderCopy(renderer,current_,nullptr,&incoming);
        SDL_SetTextureAlphaMod(current_,255);SDL_SetTextureAlphaMod(old_,255);SDL_RenderSetClipRect(renderer,clipped?&previous:nullptr);
        return true;
    }
private:
    static constexpr int borderPadding=4;
    SDL_Texture* current_=nullptr;SDL_Texture* old_=nullptr;
    int width_=0,height_=0,boundsWidth_=0,boundsHeight_=0;SDL_Rect displayed_{};bool valid_=false,moving_=false;
    int direction_=0;
    std::uint64_t revision_=0;Uint32 start_=0;
};
