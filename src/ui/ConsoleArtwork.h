#pragma once
#include "ThemeAssets.h"
#include "ThemeMetrics.h"
#include <SDL.h>
#include <SDL_image.h>
#include <pugixml.hpp>
#include <filesystem>
#include <string>
#include <string_view>
#include <unordered_map>
#include <unordered_set>
#include <algorithm>
#include <cmath>
#include "IllustrationLayout.h"
#include "ArtworkAnimator.h"
#include "ThemeColors.h"
#include "TextMotion.h"

// Optional native-theme Systems preview. Two recent textures (including cached
// misses); XML and alias resolution are prepared once, never during rendering.
class ConsoleArtwork {
public:
    ~ConsoleArtwork(){clear();}
    ConsoleArtwork()=default;
    ConsoleArtwork(const ConsoleArtwork&)=delete;
    ConsoleArtwork& operator=(const ConsoleArtwork&)=delete;
    void configure(const std::filesystem::path& theme,const std::string& section="systems") {
        clear();enabled_=false;uniformLogos_=false;aliases_.clear();profiles_.clear();descriptions_.clear();
        if(!safe(section))return;
        root_=theme/section;section_=section;
        animator_.setAcquisitionDuration(section_=="tools"?.56f:.22f);
        animator_.setEnabled(animationsAllowed_ && (section_=="tools" || section_=="activity" || section_=="systems"));
        pugi::xml_document document;
        for(const auto& path:themeAssetCandidates(section+"/console-artwork.xml",root_/"console-artwork.xml")){
            std::error_code error;const auto size=std::filesystem::file_size(path,error);
            if(!error && size<=65536 && document.load_file(path.c_str()) && document.child("consoleArtwork"))break;
            document.reset();
        }
        const auto node=document.child("consoleArtwork");if(!node)return;
        const auto fraction=[&](const char* key,float fallback){const float value=node.attribute(key).as_float(fallback);return std::isfinite(value)?std::clamp(value,0.0f,1.0f):fallback;};
        x_=fraction("x",0.52f);y_=fraction("y",0.20f);w_=fraction("width",0.40f);h_=fraction("height",0.54f);
        separator_=node.attribute("separator").as_bool(false);
        uniformLogos_=node.attribute("uniformLogos").as_bool(false);
        uniformLogoWidth_=std::max(1,node.attribute("uniformLogoWidth").as_int(768));
        uniformLogoHeight_=std::max(1,node.attribute("uniformLogoHeight").as_int(141));
        spacing_=fraction("spacing",0.025f);opacity_=std::clamp(node.attribute("opacity").as_int(230),0,255);
        const auto color=node.child("textColor");
        textColor_={channel(color,"r",145),channel(color,"g",145),channel(color,"b",150),255};
        unsigned count=0;
        for(const auto alias:node.children("alias")) {
            if(++count>128)break;
            const std::string name=alias.attribute("name").as_string(),target=alias.attribute("system").as_string();
            if(safe(name) && safe(target))aliases_.emplace(name,target);
        }
        count=0;
        for(const auto animation:node.children("animation")){
            if(++count>128)break;
            const std::string name=animation.attribute("name").as_string();
            if(safe(name))profiles_.emplace(name,ArtworkAnimator::profile(animation.attribute("profile").as_string()));
        }
        count=0;
        for(const auto description:node.children("description")){
            if(++count>128)break;
            const std::string name=description.attribute("name").as_string(),text=description.text().as_string();
            if(safe(name) && text.size()<=512)descriptions_.emplace(name,text);
        }
        enabled_=node.attribute("enabled").as_bool(false) && w_>0 && h_>0;
    }
    void setDirection(int direction){direction_=std::clamp(direction,-1,1);}
    void setArtworkCue(std::function<void(ArtworkAnimator::Cue)> cue){animator_.setCue(std::move(cue));}
    void setArtworkStartGate(std::function<bool()> gate){animator_.setStartGate(std::move(gate));}
    void setAnimationsEnabled(bool enabled){animationsAllowed_=enabled;animator_.setEnabled(enabled && (section_=="tools" || section_=="activity" || section_=="systems"));}
    bool isAnimating()const{return animator_.active();}
    void updateAnimation(Uint32 now,bool visible)const{
        const auto elapsed=animationClockPrimed_?now-animationTick_:0;
        animationTick_=now;animationClockPrimed_=true;
        if(visible)animator_.update(elapsed/1000.0f);
    }
    std::string_view description(const std::string& system)const {
        const auto alias=aliases_.find(system);const auto& id=alias==aliases_.end()?system:alias->second;
        const auto found=descriptions_.find(id);return found==descriptions_.end()?std::string_view{}:std::string_view(found->second);
    }
    bool enabled()const{return enabled_;}
    bool separator()const{return separator_;}
    bool uniformLogos()const{return uniformLogos_;}
    int uniformLogoWidth()const{return uniformLogoWidth_;}
    int uniformLogoHeight()const{return uniformLogoHeight_;}
    SDL_Color textColor()const{return textColor_;}
    int spacing(int width)const{return std::max(4,static_cast<int>(width*spacing_));}
    SDL_Rect bounds(int width,int height,int top,int bottom,int right)const {
        const auto& style=activeThemeMetrics();
        const int x=std::clamp(static_cast<int>(width*(style.illustrationX>=0?style.illustrationX:x_)),0,right);
        const bool compact=height<=360;
        const int y=compact && style.illustrationY<0?top:std::clamp(static_cast<int>(height*(style.illustrationY>=0?style.illustrationY:y_)),top,bottom);
        return {x,y,std::max(0,std::min(static_cast<int>(width*(style.illustrationWidth>=0?style.illustrationWidth:w_)),right-x)),
            std::max(0,std::min(compact && style.illustrationHeight<0?bottom-y:static_cast<int>(height*(style.illustrationHeight>=0?style.illustrationHeight:h_)),bottom-y))};
    }
    SDL_Rect draw(SDL_Renderer* renderer,const std::string& system,const SDL_Rect& bounds,SDL_Color accent=defaultThemeColors.focus,SDL_Color status=defaultThemeColors.active)const {
        if(!enabled_ || !safe(system) || bounds.w<=0 || bounds.h<=0){animator_.select(false);animationSelection_.clear();return {};}
        const auto alias=aliases_.find(system);
        const auto& id=alias==aliases_.end()?system:alias->second;
        if(id!=selected_) {
            outgoingId_=selected_;transitionDirection_=direction_;selected_=id;fitValid_=false;
            if(id==spareId_) {
                std::swap(texture_,spareTexture_);std::swap(textureId_,spareId_);
                std::swap(width_,spareWidth_);std::swap(height_,spareHeight_);std::swap(ink_,spareInk_);std::swap(visible_,spareVisible_);
            }
            if(id!=textureId_ && missing_.find(id)==missing_.end()) {
                SDL_Surface* source=loadThemeImage(section_+"/"+id+"/console.png",root_/id/"console.png");
                if(source && source->format->format!=SDL_PIXELFORMAT_RGBA32) {
                    auto* rgba=SDL_ConvertSurfaceFormat(source,SDL_PIXELFORMAT_RGBA32,0);
                    SDL_FreeSurface(source);source=rgba;
                }
                if(source) {
                    const auto content=visibleBounds(source,0);
                    // Downsample the visible source, never its empty padding.
                    const float scale=std::min(1.0f,512.0f/std::max(content.w,content.h));
                    SDL_Surface* bounded=SDL_CreateRGBSurfaceWithFormat(0,std::max(1,int(content.w*scale)),std::max(1,int(content.h*scale)),32,SDL_PIXELFORMAT_RGBA32);
                    SDL_SetSurfaceBlendMode(source,SDL_BLENDMODE_NONE);
                    // Nearest-neighbour surface scaling can drop an entire fine
                    // contour before the final texture fit. Filter once at decode.
#if SDL_VERSION_ATLEAST(2,0,16)
                    const bool scaled=bounded && SDL_SoftStretchLinear(source,&content,bounded,nullptr)==0;
#else
                    const bool scaled=bounded && SDL_BlitScaled(source,&content,bounded,nullptr)==0;
#endif
                    SDL_FreeSurface(source);source=scaled?bounded:nullptr;
                    if(!scaled)SDL_FreeSurface(bounded);
                }
                const auto ink=visibleBounds(source,16);
                const auto visible=visibleBounds(source,0);
                SDL_Texture* loaded=source?SDL_CreateTextureFromSurface(renderer,source):nullptr;
                SDL_FreeSurface(source);
                if(loaded) {
                    SDL_DestroyTexture(spareTexture_);spareTexture_=texture_;spareId_=std::move(textureId_);
                    spareWidth_=width_;spareHeight_=height_;spareInk_=ink_;spareVisible_=visible_;
                    texture_=loaded;textureId_=id;ink_=ink;visible_=visible;
                    SDL_QueryTexture(texture_,nullptr,nullptr,&width_,&height_);
                    SDL_SetTextureBlendMode(texture_,SDL_BLENDMODE_BLEND);
                    SDL_SetTextureAlphaMod(texture_,opacity_);
#if SDL_VERSION_ATLEAST(2,0,12)
                    SDL_SetTextureScaleMode(texture_,SDL_ScaleModeLinear);
#endif
                }else if(missing_.size()<128)missing_.insert(id);
            }
        }
        const bool available=id==textureId_ && texture_ && width_>0 && height_>0;
        if(animationSelection_!=system){
            animationSelection_=system;const auto profile=profiles_.find(id);
            animator_.setProfile(profile==profiles_.end()?ArtworkAnimator::Profile::Default:profile->second);
            animator_.select(available);
        }
        if(!available){animator_.select(false);return {};}
        if(!fitValid_ || !SDL_RectEquals(&bounds,&fittedArea_)) {
            fittedArea_=bounds;fittedDest_=illustrationRect(bounds,visible_,ink_);
            effectArea_={fittedDest_.x+(ink_.x-visible_.x)*fittedDest_.w/visible_.w,
                fittedDest_.y+(ink_.y-visible_.y)*fittedDest_.h/visible_.h,
                std::max(1,ink_.w*fittedDest_.w/visible_.w),std::max(1,ink_.h*fittedDest_.h/visible_.h)};
            fitValid_=true;
        }
        const auto frame=animator_.sample();
        if(section_=="tools" && frame.state==ArtworkAnimator::State::Acquire &&
           transitionDirection_ && spareTexture_ && spareId_==outgoingId_){
            const float p=frame.acquisition;
            const float tail=p-1;
            // Keep both illustrations on one reel. The final overshoot is
            // only a few pixels even on tall previews.
            const float position=1+1.68f*tail*tail*tail+.68f*tail*tail;
            auto outgoing=illustrationRect(bounds,spareVisible_,spareInk_);
            auto incoming=fittedDest_;
            const int distance=(outgoing.h+incoming.h)/2+std::max(4,bounds.h/30);
            const int offset=transitionDirection_*int(std::lround(distance*position));
            outgoing.y-=offset;
            incoming.y+=transitionDirection_*distance-offset;
            drawClipped(renderer,spareTexture_,&spareVisible_,outgoing,bounds);
            drawClipped(renderer,texture_,&visible_,incoming,bounds);
        }else if(!animator_.render(renderer,texture_,visible_,fittedDest_,bounds,effectArea_,Uint8(opacity_),accent,status))return {};
        if(animator_.active())TextMotion::request(SDL_GetTicks(),animator_.frameDelay());
        return fittedDest_;
    }
    void clear()const{
        animator_.reset();animationSelection_.clear();outgoingId_.clear();animationClockPrimed_=false;
        SDL_DestroyTexture(texture_);SDL_DestroyTexture(spareTexture_);texture_=spareTexture_=nullptr;fitValid_=false;
        selected_.clear();textureId_.clear();spareId_.clear();missing_.clear();width_=height_=spareWidth_=spareHeight_=0;ink_=spareInk_=visible_=spareVisible_={};
    }
private:
    static void drawClipped(SDL_Renderer* renderer,SDL_Texture* texture,const SDL_Rect* source,
                            const SDL_Rect& destination,const SDL_Rect& bounds){
        SDL_Rect previous{},clip=bounds;
        const bool clipped=SDL_RenderIsClipEnabled(renderer);
        if(clipped){SDL_RenderGetClipRect(renderer,&previous);if(!SDL_IntersectRect(&previous,&bounds,&clip))return;}
        SDL_RenderSetClipRect(renderer,&clip);
        SDL_RenderCopy(renderer,texture,source,&destination);
        SDL_RenderSetClipRect(renderer,clipped?&previous:nullptr);
    }
    static SDL_Rect visibleBounds(SDL_Surface* surface,int minimumAlpha) {
        if(!surface)return {};
        SDL_Rect full{0,0,surface->w,surface->h};
        if(SDL_LockSurface(surface)!=0)return full;
        int left=surface->w,top=surface->h,right=-1,bottom=-1;
        for(int y=0;y<surface->h;++y)for(int x=0;x<surface->w;++x) {
            const auto* pixel=static_cast<const Uint8*>(surface->pixels)+y*surface->pitch+x*4;
            // Only an optical anchor: ALL pixels, including faint lines, render.
            if(pixel[3]>minimumAlpha){left=std::min(left,x);right=std::max(right,x);top=std::min(top,y);bottom=std::max(bottom,y);}
        }
        SDL_UnlockSurface(surface);
        return right>=left && bottom>=top?SDL_Rect{left,top,right-left+1,bottom-top+1}:full;
    }
    static bool safe(const std::string& id){return !id.empty() && id.size()<128 && id!="." && id!=".." && id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-_")==std::string::npos;}
    static Uint8 channel(pugi::xml_node node,const char* name,int fallback){return static_cast<Uint8>(std::clamp(node.attribute(name).as_int(fallback),0,255));}
    bool enabled_=false,separator_=false,uniformLogos_=false;
    int uniformLogoWidth_=768,uniformLogoHeight_=141;
    float x_=0.52f,y_=0.20f,w_=0.40f,h_=0.54f,spacing_=0.025f;
    int opacity_=230;
    SDL_Color textColor_{145,145,150,255};
    std::filesystem::path root_;
    std::string section_;
    std::unordered_map<std::string,std::string> descriptions_;
    std::unordered_map<std::string,std::string> aliases_;
    std::unordered_map<std::string,ArtworkAnimator::Profile> profiles_;
    mutable std::string selected_,textureId_,spareId_;
    mutable std::unordered_set<std::string> missing_;
    mutable SDL_Texture* texture_=nullptr;
    mutable SDL_Texture* spareTexture_=nullptr;
    mutable std::string outgoingId_;
    int direction_=0;
    mutable int transitionDirection_=0;
    mutable int width_=0,height_=0,spareWidth_=0,spareHeight_=0;
    mutable SDL_Rect ink_{},spareInk_{},visible_{},spareVisible_{},fittedArea_{},fittedDest_{};
    mutable bool fitValid_=false;
    bool animationsAllowed_=false;
    mutable ArtworkAnimator animator_;
    mutable std::string animationSelection_;
    mutable Uint32 animationTick_=0;
    mutable bool animationClockPrimed_=false;
    mutable SDL_Rect effectArea_{};
};
