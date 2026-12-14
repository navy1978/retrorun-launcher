#pragma once
#include "ThemeColors.h"
#include "model/ThemeOptions.h"
#include "ThemeMetrics.h"
#include "ThemeAssets.h"
#include <cmath>
#include <pugixml.hpp>
#include <filesystem>
#include <map>
#include <string>
#include <vector>
#include <stdexcept>
#include <algorithm>

struct ThemeTrack {std::string id,label;std::filesystem::path path;};
struct NativeTheme {std::string id="default",name="Neon Red";bool highContrastOwn=false;ThemeColors colors;ThemeMetrics metrics;SDL_Color neon{0,0,0,0},ambient{195,0,25,255};std::filesystem::path directory;std::map<std::string,std::filesystem::path> assets;std::vector<ThemeTrack> tracks;bool inheritSounds=true;};
inline NativeTheme withHighContrast(NativeTheme theme,bool enabled){
    // I temi che hanno una variante ad alto contrasto propria non vengono
    // sovrascritti: il Game Boy resta verde chiaro anche col contrasto acceso.
    if(enabled && theme.highContrastOwn){return theme;}
    if(enabled){
        auto& c=theme.colors;
        c.background={8,8,12,255};c.text={255,255,255,255};c.label={187,187,191,255};
        c.panel={16,16,20,255};c.row={24,24,28,255};
        c.separator={85,85,92,255};c.selectedRow={36,36,42,255};
        c.overlay={4,4,8,255};c.track={100,100,106,255};c.disabled={170,170,176,255};
    }
    return theme;
}
inline SDL_Color nativeThemeColor(const std::string& text){
    if((text.size()!=7 && text.size()!=9) || text[0]!='#')throw std::runtime_error("Theme colors require #RRGGBB or #RRGGBBAA");
    unsigned value=0;for(std::size_t i=1;i<text.size();++i){const auto c=text[i];const int digit=c>='0' && c<='9'?c-'0':c>='a' && c<='f'?c-'a'+10:c>='A' && c<='F'?c-'A'+10:-1;if(digit<0)throw std::runtime_error("Invalid theme color");value=(value<<4)|unsigned(digit);}
    if(text.size()==7)value=(value<<8)|255;
    return {Uint8(value>>24),Uint8(value>>16),Uint8(value>>8),Uint8(value)};
}
inline NativeTheme readNativeTheme(const std::filesystem::path& file,const std::string& id){
    if(!validNativeThemeId(id))throw std::runtime_error("Invalid theme identifier");
    std::error_code error;const auto bytes=std::filesystem::file_size(file,error);
    if(error || bytes>65536)throw std::runtime_error("Theme manifest unavailable or too large");
    pugi::xml_document xml;if(!xml.load_file(file.c_str()))throw std::runtime_error("Invalid theme XML");
    const auto root=xml.child("theme");if(!root || std::string(root.attribute("version").value())!="1")throw std::runtime_error("Unsupported native theme version");
    NativeTheme result;result.directory=file.parent_path();result.id=id;result.name=root.attribute("name").as_string(id.c_str());
    if(result.name.empty() || result.name.size()>128)throw std::runtime_error("Invalid theme name");
    const std::map<std::string,SDL_Color ThemeColors::*> fields{
        {"text",&ThemeColors::text},{"label",&ThemeColors::label},{"heading",&ThemeColors::heading},
        {"focus",&ThemeColors::focus},{"active",&ThemeColors::active},{"disabled",&ThemeColors::disabled},
        {"panel",&ThemeColors::panel},{"row",&ThemeColors::row},{"separator",&ThemeColors::separator},
        {"background",&ThemeColors::background},{"selectedRow",&ThemeColors::selectedRow},
        {"overlay",&ThemeColors::overlay},{"track",&ThemeColors::track}};
    for(auto value:root.child("colors").attributes()){
        const auto found=fields.find(value.name());if(found==fields.end())throw std::runtime_error("Unknown theme color token");
        result.colors.*(found->second)=nativeThemeColor(value.value());
    }
    result.ambient=result.colors.active;
    result.ambient.a=112;
    const auto contrast=root.child("highContrast");
    if(contrast && contrast.attribute("own").as_bool(false))result.highContrastOwn=true;
    if(const auto artwork=root.child("artwork")){
        if(artwork.attribute("neon")){
            result.neon=nativeThemeColor(artwork.attribute("neon").value());
            if(result.neon.a!=255)throw std::runtime_error("Neon artwork color must be opaque");
        }
        if(artwork.attribute("ambient"))result.ambient=nativeThemeColor(artwork.attribute("ambient").value());
    }
    const auto integer=[&](pugi::xml_node node,const char* key,int fallback,int minimum,int maximum){
        if(!node.attribute(key))return fallback;const std::string text=node.attribute(key).value();
        std::size_t used=0;int value;try{value=std::stoi(text,&used);}catch(...){throw std::runtime_error("Invalid theme metric");}
        if(used!=text.size() || value<minimum || value>maximum)throw std::runtime_error("Theme metric outside readable range");return value;
    };
    const auto fraction=[&](const char* key,float fallback,float minimum,float maximum){
        const auto attribute=root.child("layout").attribute(key);if(!attribute)return fallback;
        const std::string text=attribute.value();std::size_t used=0;float value;
        try{value=std::stof(text,&used);}catch(...){throw std::runtime_error("Invalid theme layout");}
        if(used!=text.size() || !std::isfinite(value) || value<minimum || value>maximum)throw std::runtime_error("Theme layout outside bounds");return value;
    };
    auto& metrics=result.metrics;const auto type=root.child("typography");
    metrics.heading=integer(type,"heading",24,18,36);metrics.menu=integer(type,"menu",20,16,28);
    metrics.secondary=integer(type,"secondary",17,14,24);metrics.footer=integer(type,"footer",14,12,20);metrics.log=integer(type,"log",16,12,24);
    metrics.font=type.attribute("font").value();if(!metrics.font.empty() && !safeThemePath(metrics.font))throw std::runtime_error("Invalid theme font path");
    metrics.padding=integer(root.child("layout"),"padding",12,6,24);metrics.rowGap=integer(root.child("layout"),"rowGap",3,0,10);
    metrics.contentInset=fraction("contentInset",-1,0.025f,0.20f);metrics.rowScale=fraction("rowScale",1,0.75f,1.50f);metrics.gameTop=fraction("gameTop",-1,0.10f,0.35f);
    metrics.illustrationX=fraction("illustrationX",-1,0.35f,0.75f);metrics.illustrationY=fraction("illustrationY",-1,0.10f,0.35f);
    metrics.illustrationWidth=fraction("illustrationWidth",-1,0.15f,0.60f);metrics.illustrationHeight=fraction("illustrationHeight",-1,0.20f,0.70f);
    unsigned entries=0;for(auto entry:root.child("assets").children("asset")){
        if(++entries>256)throw std::runtime_error("Too many theme asset mappings");
        const std::string logical=entry.attribute("name").value(),path=entry.attribute("path").value();
        if(!safeThemePath(logical) || !safeThemePath(path) || !result.assets.emplace(logical,result.directory/path).second)throw std::runtime_error("Invalid or duplicate theme asset mapping");
    }
    const auto audio=root.child("audio");
    result.inheritSounds=audio.attribute("inheritSounds").as_bool(true);
    for(auto track:audio.children("track")){
        ThemeTrack value{track.attribute("id").value(),track.attribute("label").value(),track.attribute("path").value()};
        if(result.tracks.size()>=32 || !validNativeThemeId(value.id) || value.label.empty() ||
           value.label.size()>128 || !safeThemePath(value.path) ||
           std::any_of(result.tracks.begin(),result.tracks.end(),[&](const auto& other){return other.id==value.id;}))
            throw std::runtime_error("Invalid theme soundtrack");
        value.path=result.directory/value.path;
        result.tracks.push_back(std::move(value));
    }
    return result;
}
// Reads only on startup or when the theme chooser is opened. Missing assets keep
// using the existing default asset pipeline on a per-file basis.
class NativeThemeRepository {
public:
    NativeThemeRepository(std::filesystem::path bundled,std::filesystem::path user):bundled_(std::move(bundled)),user_(std::move(user)){}
    NativeTheme load(const std::string& id)const{
        const std::string suffix="-high-contrast";
        if(id.size()>suffix.size() && id.compare(id.size()-suffix.size(),suffix.size(),suffix)==0)
            return withHighContrast(load(id.substr(0,id.size()-suffix.size())),true);
        if(!validNativeThemeId(id))throw std::runtime_error("Invalid theme identifier");
        for(const auto& root:{user_,bundled_}){
            if(root.empty())continue;const auto file=root/id/"theme.xml";
            std::error_code error;
            if(std::filesystem::exists(file,error)){
                auto theme=readNativeTheme(file,id);
                if(root==bundled_ && id!="default" && theme.tracks.empty()){
                    const auto defaultFile=bundled_/"default/theme.xml";
                    if(std::filesystem::is_regular_file(defaultFile,error))
                        theme.tracks=readNativeTheme(defaultFile,"default").tracks;
                }
                return theme;
            }
        }
        if(id=="default")return {};
        throw std::runtime_error("Selected theme is unavailable");
    }
    std::vector<NativeTheme> list()const{
        std::map<std::string,bool> ids{{"default",true}};
        for(const auto& root:{bundled_,user_}){
            if(root.empty())continue;std::error_code error;unsigned examined=0;
            for(std::filesystem::directory_iterator it(root,error),end;!error && it!=end && examined<256;it.increment(error),++examined){
                const auto id=it->path().filename().string();if(validNativeThemeId(id))ids[id]=true;
                if(ids.size()>=32)break;
            }
        }
        std::vector<NativeTheme> result;
        try{result.push_back(load("default"));}catch(...){result.push_back({});}
        for(const auto& [id,unused]:ids)if(id!="default" && id!="high-contrast" && id!="art-book-water-native")try{result.push_back(load(id));}catch(const std::exception&){}
        std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){return a.name<b.name;});
        return result;
    }
private:std::filesystem::path bundled_,user_;
};
