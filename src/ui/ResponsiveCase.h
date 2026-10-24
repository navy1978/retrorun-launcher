#pragma once
#include <SDL.h>
#include <algorithm>
#include <array>

// Native theme style, supplied by the owner rather than tied to a system name.
// A future theme adapter can provide these values without changing artwork fit.
struct CoverCaseTheme {
    SDL_Color edge{195,195,205,190};
    SDL_Color highlight{255,255,255,225};
    int referenceThickness=6;
    bool shadow=true;
};

// One tiny procedural nine-patch atlas per artwork component/renderer. The
// center stays transparent. Corner squares scale uniformly; edges extend only
// along their length. Geometry is retained until the final picture bounds change.
class ResponsiveCase {
public:
    ~ResponsiveCase(){clear();}
    ResponsiveCase()=default;
    ResponsiveCase(const ResponsiveCase&)=delete;
    ResponsiveCase& operator=(const ResponsiveCase&)=delete;
    void setTheme(const CoverCaseTheme& theme){clear();theme_=theme;}
    int margin(int viewportHeight) const {
        return std::clamp(theme_.referenceThickness*std::max(1,viewportHeight)/480,3,10)+2;
    }
    SDL_Rect prepare(SDL_Renderer* renderer,const SDL_Rect& picture,int thickness){
        if(!atlas_ && !attempted_)create(renderer);
        if(picture.x!=picture_.x || picture.y!=picture_.y || picture.w!=picture_.w || picture.h!=picture_.h || thickness!=thickness_){
            picture_=picture;thickness_=thickness;
            frame_={picture.x-thickness,picture.y-thickness,picture.w+2*thickness,picture.h+2*thickness};
            bands_={SDL_Rect{frame_.x,frame_.y,frame_.w,thickness},
                    SDL_Rect{frame_.x,picture.y+picture.h,frame_.w,thickness},
                    SDL_Rect{frame_.x,picture.y,thickness,picture.h},
                    SDL_Rect{picture.x+picture.w,picture.y,thickness,picture.h}};
            const int corner=std::max(1,std::min({2*thickness,frame_.w/2,frame_.h/2}));
            const int xs[]={frame_.x,frame_.x+corner,frame_.x+frame_.w-corner};
            const int ys[]={frame_.y,frame_.y+corner,frame_.y+frame_.h-corner};
            for(int y=0;y<3;++y)for(int x=0;x<3;++x)
                slices_[y*3+x]={xs[x],ys[y],x==1?frame_.w-2*corner:corner,y==1?frame_.h-2*corner:corner};
        }
        return frame_;
    }
    void shadow(SDL_Renderer* renderer)const{
        if(!theme_.shadow)return;
        const SDL_BlendMode old=blend(renderer);
        SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer,0,0,0,65);
        SDL_Rect rect{frame_.x+2,frame_.y+2,frame_.w,frame_.h};SDL_RenderFillRect(renderer,&rect);
        SDL_SetRenderDrawBlendMode(renderer,old);
    }
    void draw(SDL_Renderer* renderer)const{
        if(!atlas_)return;
        const bool clipped=SDL_RenderIsClipEnabled(renderer);SDL_Rect previousClip{};SDL_RenderGetClipRect(renderer,&previousClip);
        // Confine the nine-patch to the frame ring. This also prevents linear
        // texture sampling on older SDL versions from bleeding onto the cover.
        for(auto band:bands_){
            if(clipped && !SDL_IntersectRect(&band,&previousClip,&band))continue;
            SDL_RenderSetClipRect(renderer,&band);
            for(int y=0;y<3;++y)for(int x=0;x<3;++x){
                if(x==1 && y==1)continue;
                const SDL_Rect source{x*8,y*8,8,8};const auto& dest=slices_[y*3+x];
                if(dest.w>0 && dest.h>0 && SDL_HasIntersection(&dest,&band))SDL_RenderCopy(renderer,atlas_,&source,&dest);
            }
        }
        SDL_RenderSetClipRect(renderer,clipped?&previousClip:nullptr);
        // Short edge glints suggest clear plastic without stretching a diagonal
        // reflection across covers of unrelated shapes. No texture is modified.
        const auto old=blend(renderer);Uint8 r,g,b,a;SDL_GetRenderDrawColor(renderer,&r,&g,&b,&a);
        SDL_SetRenderDrawBlendMode(renderer,SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer,theme_.highlight.r,theme_.highlight.g,theme_.highlight.b,45);
        const int inset=std::max(1,thickness_/2);
        SDL_RenderDrawLine(renderer,picture_.x+inset,picture_.y+inset,picture_.x+inset,picture_.y+std::max(inset,picture_.h/3));
        SDL_RenderDrawLine(renderer,picture_.x+picture_.w/2,picture_.y+inset,picture_.x+picture_.w-inset-1,picture_.y+inset);
        SDL_SetRenderDrawColor(renderer,r,g,b,a);SDL_SetRenderDrawBlendMode(renderer,old);
    }
    void clear(){SDL_DestroyTexture(atlas_);atlas_=nullptr;attempted_=false;picture_={};thickness_=0;}
private:
    static SDL_BlendMode blend(SDL_Renderer* renderer){SDL_BlendMode mode;SDL_GetRenderDrawBlendMode(renderer,&mode);return mode;}
    void create(SDL_Renderer* renderer){
        attempted_=true;
        SDL_Surface* surface=SDL_CreateRGBSurfaceWithFormat(0,24,24,32,SDL_PIXELFORMAT_ARGB8888);
        if(!surface)return;
        SDL_FillRect(surface,nullptr,0);
        auto* pixels=static_cast<Uint32*>(surface->pixels);
        for(int y=0;y<24;++y)for(int x=0;x<24;++x){
            const int distance=std::min({x,y,23-x,23-y});
            // Cut only the extreme corner pixel; no stretched diagonal sheen.
            if((x==0 || x==23) && (y==0 || y==23))continue;
            SDL_Color color=theme_.edge;
            if(distance==0){color.a=static_cast<Uint8>(color.a/2);}
            else if(distance==1 && (y<4 || x<4))color=theme_.highlight;
            else if(distance==3){color.r/=2;color.g/=2;color.b/=2;}
            if(distance<4)pixels[y*(surface->pitch/4)+x]=SDL_MapRGBA(surface->format,color.r,color.g,color.b,color.a);
        }
        atlas_=SDL_CreateTextureFromSurface(renderer,surface);SDL_FreeSurface(surface);
        if(atlas_)SDL_SetTextureBlendMode(atlas_,SDL_BLENDMODE_BLEND);
    }
    CoverCaseTheme theme_{};
    SDL_Texture* atlas_=nullptr;
    bool attempted_=false;
    SDL_Rect picture_{},frame_{};
    int thickness_=0;
    std::array<SDL_Rect,9>slices_{};
    std::array<SDL_Rect,4>bands_{};
};
