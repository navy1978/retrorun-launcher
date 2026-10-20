#pragma once
#include <SDL.h>
#include <SDL_image.h>
#include <pugixml.hpp>
#include <filesystem>
#include <string>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <cmath>

// Optional native-theme Systems preview. Two recent textures (including cached
// misses); XML and alias resolution are prepared once, never during rendering.
class ConsoleArtwork {
public:
    ~ConsoleArtwork(){clear();}
    ConsoleArtwork()=default;
    ConsoleArtwork(const ConsoleArtwork&)=delete;
    ConsoleArtwork& operator=(const ConsoleArtwork&)=delete;
    void configure(const std::filesystem::path& theme,const std::string& section="systems") {
        clear();enabled_=false;aliases_.clear();
        if(!safe(section))return;
        root_=theme/section;
        std::error_code error;const auto path=root_/"console-artwork.xml";
        const auto size=std::filesystem::file_size(path,error);
        if(error || size>65536)return;
        pugi::xml_document document;if(!document.load_file(path.c_str()))return;
        const auto node=document.child("consoleArtwork");if(!node)return;
        const auto fraction=[&](const char* key,float fallback){const float value=node.attribute(key).as_float(fallback);return std::isfinite(value)?std::clamp(value,0.0f,1.0f):fallback;};
        x_=fraction("x",0.52f);y_=fraction("y",0.20f);w_=fraction("width",0.40f);h_=fraction("height",0.54f);
        spacing_=fraction("spacing",0.025f);opacity_=std::clamp(node.attribute("opacity").as_int(230),0,255);
        const auto color=node.child("textColor");
        textColor_={channel(color,"r",145),channel(color,"g",145),channel(color,"b",150),255};
        unsigned count=0;
        for(const auto alias:node.children("alias")) {
            if(++count>128)break;
            const std::string name=alias.attribute("name").as_string(),target=alias.attribute("system").as_string();
            if(safe(name) && safe(target))aliases_.emplace(name,target);
        }
        enabled_=node.attribute("enabled").as_bool(false) && w_>0 && h_>0;
    }
    bool enabled()const{return enabled_;}
    SDL_Color textColor()const{return textColor_;}
    int spacing(int width)const{return std::max(4,static_cast<int>(width*spacing_));}
    SDL_Rect bounds(int width,int height,int top,int bottom,int right)const {
        const int x=std::clamp(static_cast<int>(width*x_),0,right);
        const int y=std::clamp(static_cast<int>(height*y_),top,bottom);
        return {x,y,std::max(0,std::min(static_cast<int>(width*w_),right-x)),
            std::max(0,std::min(static_cast<int>(height*h_),bottom-y))};
    }
    SDL_Rect draw(SDL_Renderer* renderer,const std::string& system,const SDL_Rect& bounds)const {
        if(!enabled_ || !safe(system) || bounds.w<=0 || bounds.h<=0)return {};
        const auto alias=aliases_.find(system);
        const auto& id=alias==aliases_.end()?system:alias->second;
        if(id!=selected_) {
            selected_=id;
            if(id==spareId_) {
                std::swap(texture_,spareTexture_);std::swap(textureId_,spareId_);
                std::swap(width_,spareWidth_);std::swap(height_,spareHeight_);std::swap(ink_,spareInk_);
            }
            if(id!=textureId_ && missing_.find(id)==missing_.end()) {
                SDL_Surface* source=IMG_Load((root_/id/"console.png").c_str());
                if(source && std::max(source->w,source->h)>512) {
                    const float scale=512.0f/std::max(source->w,source->h);
                    SDL_Surface* small=SDL_CreateRGBSurfaceWithFormat(0,std::max(1,static_cast<int>(source->w*scale)),std::max(1,static_cast<int>(source->h*scale)),32,SDL_PIXELFORMAT_RGBA32);
                    SDL_SetSurfaceBlendMode(source,SDL_BLENDMODE_NONE);
                    const bool scaled=small && SDL_BlitScaled(source,nullptr,small,nullptr)==0;
                    SDL_FreeSurface(source);source=scaled?small:nullptr;
                    if(!scaled)SDL_FreeSurface(small);
                }
                if(source && source->format->format!=SDL_PIXELFORMAT_RGBA32) {
                    auto* rgba=SDL_ConvertSurfaceFormat(source,SDL_PIXELFORMAT_RGBA32,0);
                    SDL_FreeSurface(source);source=rgba;
                }
                const auto ink=visibleBounds(source);
                SDL_Texture* loaded=source?SDL_CreateTextureFromSurface(renderer,source):nullptr;
                SDL_FreeSurface(source);
                if(loaded) {
                    SDL_DestroyTexture(spareTexture_);spareTexture_=texture_;spareId_=std::move(textureId_);
                    spareWidth_=width_;spareHeight_=height_;spareInk_=ink_;
                    texture_=loaded;textureId_=id;ink_=ink;
                    SDL_QueryTexture(texture_,nullptr,nullptr,&width_,&height_);
                    SDL_SetTextureBlendMode(texture_,SDL_BLENDMODE_BLEND);
                    SDL_SetTextureAlphaMod(texture_,opacity_);
#if SDL_VERSION_ATLEAST(2,0,12)
                    SDL_SetTextureScaleMode(texture_,SDL_ScaleModeLinear);
#endif
                }else if(missing_.size()<128)missing_.insert(id);
            }
        }
        if(id!=textureId_ || !texture_ || width_<=0 || height_<=0)return {};
        // Center the visible drawing, not nearly invisible alpha padding. Fit
        // symmetric extents around that anchor so every source pixel remains
        // inside the same preview box; no cropping or pixel alteration.
        const float cx=ink_.x+ink_.w/2.0f,cy=ink_.y+ink_.h/2.0f;
        const float extentW=2*std::max(cx,width_-cx),extentH=2*std::max(cy,height_-cy);
        const float scale=std::min({1.0f,bounds.w/extentW,bounds.h/extentH});
        SDL_Rect dest{0,0,std::max(1,static_cast<int>(width_*scale)),std::max(1,static_cast<int>(height_*scale))};
        dest.x=std::clamp(static_cast<int>(bounds.x+bounds.w/2.0f-cx*scale),bounds.x,bounds.x+bounds.w-dest.w);
        dest.y=std::clamp(static_cast<int>(bounds.y+bounds.h/2.0f-cy*scale),bounds.y,bounds.y+bounds.h-dest.h);
        if(SDL_RenderCopy(renderer,texture_,nullptr,&dest)!=0)return {};
        return dest;
    }
    void clear()const{
        SDL_DestroyTexture(texture_);SDL_DestroyTexture(spareTexture_);texture_=spareTexture_=nullptr;
        selected_.clear();textureId_.clear();spareId_.clear();missing_.clear();width_=height_=spareWidth_=spareHeight_=0;ink_=spareInk_={};
    }
private:
    static SDL_Rect visibleBounds(SDL_Surface* surface) {
        if(!surface)return {};
        SDL_Rect full{0,0,surface->w,surface->h};
        if(SDL_LockSurface(surface)!=0)return full;
        int left=surface->w,top=surface->h,right=-1,bottom=-1;
        for(int y=0;y<surface->h;++y)for(int x=0;x<surface->w;++x) {
            const auto* pixel=static_cast<const Uint8*>(surface->pixels)+y*surface->pitch+x*4;
            // Only an optical anchor: ALL pixels, including faint lines, render.
            if(pixel[3]>16){left=std::min(left,x);right=std::max(right,x);top=std::min(top,y);bottom=std::max(bottom,y);}
        }
        SDL_UnlockSurface(surface);
        return right>=left && bottom>=top?SDL_Rect{left,top,right-left+1,bottom-top+1}:full;
    }
    static bool safe(const std::string& id){return !id.empty() && id.size()<128 && id!="." && id!=".." && id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")==std::string::npos;}
    static Uint8 channel(pugi::xml_node node,const char* name,int fallback){return static_cast<Uint8>(std::clamp(node.attribute(name).as_int(fallback),0,255));}
    bool enabled_=false;
    float x_=0.52f,y_=0.20f,w_=0.40f,h_=0.54f,spacing_=0.025f;
    int opacity_=230;
    SDL_Color textColor_{145,145,150,255};
    std::filesystem::path root_;
    std::unordered_map<std::string,std::string> aliases_;
    mutable std::string selected_,textureId_,spareId_;
    mutable std::unordered_set<std::string> missing_;
    mutable SDL_Texture* texture_=nullptr;
    mutable SDL_Texture* spareTexture_=nullptr;
    mutable int width_=0,height_=0,spareWidth_=0,spareHeight_=0;
    mutable SDL_Rect ink_{},spareInk_{};
};
