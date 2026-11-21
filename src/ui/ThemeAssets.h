#pragma once
#include <SDL.h>
#include <filesystem>
#include <map>
#include <vector>
#include <string>
#include <algorithm>
#include "FileImage.h"

inline std::filesystem::path defaultThemeDirectory(){
    static const auto root=[] {
        char* base=SDL_GetBasePath();const std::filesystem::path executable=base?base:".";SDL_free(base);
        for(const auto& path:{executable/"resources/themes/default",executable/"../resources/themes/default",std::filesystem::path("/usr/share/retrorun-launcher/themes/default")}){
            std::error_code error;if(std::filesystem::is_directory(path,error))return path;
        }
        return std::filesystem::path{};
    }();return root;
}
inline bool safeThemePath(const std::filesystem::path& path){
    if(path.empty() || path.is_absolute() || path.string().size()>512)return false;
    for(const auto& part:path)if(part=="..")return false;
    return true;
}
// Presentation-only theme context. Resolve once on a cache miss, never query the
// filesystem from an unchanged frame. Existing view texture caches own decoding.
struct ThemeAssetContext {
    SDL_Color neon{0,0,0,0}; // Opt-in artwork recoloring, applied once before texture upload.
    std::vector<std::filesystem::path> roots;
    std::map<std::string,std::filesystem::path> overrides;
    std::map<std::string,std::vector<std::filesystem::path>> candidates;
};
inline ThemeAssetContext& themeAssetContext(){static ThemeAssetContext value;return value;}
inline void configureThemeAssets(std::vector<std::filesystem::path> roots,std::map<std::string,std::filesystem::path> overrides={},SDL_Color neon={0,0,0,0}){
    auto& context=themeAssetContext();context.neon=neon;context.roots=std::move(roots);context.overrides=std::move(overrides);context.candidates.clear();
}
inline std::vector<std::filesystem::path> themeAssetCandidates(const std::string& relative,const std::filesystem::path& fallback={}){
    if(!safeThemePath(relative))return {};
    auto& context=themeAssetContext();
    if(context.roots.empty() && context.overrides.empty() && !fallback.empty()){
        std::error_code error;return std::filesystem::is_regular_file(fallback,error)?std::vector<std::filesystem::path>{fallback}:std::vector<std::filesystem::path>{};
    }
    const auto key=relative+'\n'+fallback.string();
    if(const auto found=context.candidates.find(key);found!=context.candidates.end())return found->second;
    std::vector<std::filesystem::path> result;const auto add=[&](const auto& file){
        std::error_code error;if(!file.empty() && std::filesystem::is_regular_file(file,error) && std::find(result.begin(),result.end(),file)==result.end())result.push_back(file);
    };
    if(const auto it=context.overrides.find(relative);it!=context.overrides.end())add(it->second);
    for(const auto& root:context.roots)if(!root.empty())add(root/relative);
    add(fallback);const auto builtIn=defaultThemeDirectory();if(!builtIn.empty())add(builtIn/relative);
    if(context.candidates.size()<4096)context.candidates.emplace(key,result);
    return result;
}
inline std::filesystem::path themeAsset(const std::string& relative,const std::filesystem::path& fallback={}){
    const auto candidates=themeAssetCandidates(relative,fallback);return candidates.empty()?std::filesystem::path{}:candidates.front();
}
// Recolor only the dedicated console illustrations. Never transform game
// artwork, brand logos, status warnings or arbitrary third-party theme assets.
inline SDL_Surface* recolorNeonArtwork(SDL_Surface* source,SDL_Color target){
    if(!source || !target.a)return source;
    auto* image=SDL_ConvertSurfaceFormat(source,SDL_PIXELFORMAT_RGBA32,0);
    if(!image)return source;
    if(SDL_LockSurface(image)){SDL_FreeSurface(image);return source;}
    for(int y=0;y<image->h;++y){auto* row=static_cast<Uint8*>(image->pixels)+y*image->pitch;
        for(int x=0;x<image->w;++x){auto* p=row+x*4;
            if(target.r==target.g && target.g==target.b){
                // Preserve luminous line artwork when removing its neon hue.
                const auto gray=std::max({p[0],p[1],p[2]});
                p[0]=p[1]=p[2]=Uint8((unsigned(gray)*target.r+127u)/255u);continue;
            }
            if(!p[3] || int(p[0])<=int(p[1])+12 || int(p[0])<=int(p[2])+12)continue;
            const unsigned neutral=std::min(p[1],p[2]),emission=p[0]-neutral;
            p[0]=Uint8(neutral+(emission*target.r+127)/255);
            p[1]=Uint8(neutral+(emission*target.g+127)/255);
            p[2]=Uint8(neutral+(emission*target.b+127)/255);
        }
    }
    SDL_UnlockSurface(image);SDL_FreeSurface(source);return image;
}
inline SDL_Surface* loadThemeImage(const std::string& relative,const std::filesystem::path& fallback={}){
    const bool illustration=relative.size()>12 && relative.compare(relative.size()-12,12,"/console.png")==0;
    for(const auto& file:themeAssetCandidates(relative,fallback))if(auto* image=readFileImage(file)){
        const auto neon=themeAssetContext().neon;
        return illustration && neon.a?recolorNeonArtwork(image,neon):image;
    }
    return nullptr;
}
inline SDL_Texture* loadThemeTexture(SDL_Renderer* renderer,const std::string& relative,const std::filesystem::path& fallback={}){
    auto* image=loadThemeImage(relative,fallback);auto* texture=image?SDL_CreateTextureFromSurface(renderer,image):nullptr;SDL_FreeSurface(image);return texture;
}
