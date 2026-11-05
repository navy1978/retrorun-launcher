#pragma once
#include "TextRenderer.h"
#include <array>
#include <string>
#include <string_view>

struct LogSeveritySpan {
    std::size_t offset=0,length=0;
    bool error=false;
};
inline LogSeveritySpan logSeverity(std::string_view text){
    LogSeveritySpan result;std::size_t first=std::string_view::npos;
    for(const auto token:{std::string_view("[ERROR]"),std::string_view("[WARNING]"),std::string_view("[WARN]"),std::string_view("[INFO]"),std::string_view("[DEBUG]")}){
        const auto at=text.find(token);
        if(at!=std::string_view::npos && at<first){first=at;result=(token=="[INFO]" || token=="[DEBUG]")?LogSeveritySpan{}:LogSeveritySpan{at,token.size(),token=="[ERROR]"};}
    }
    return result;
}
// Cache only visible rows. Prefix/suffix keep the normal text color; a level
// token has one semantic color, with no parsing/measurement on unchanged frames.
class LogLine {
public:
    void draw(SDL_Renderer* renderer,TTF_Font* font,const std::string& text,int x,int y,int height,SDL_Color normal){
        if(font_!=font || source_!=text){
            clear();font_=font;source_=text;level_=logSeverity(text);
            if(level_.length){parts_[0]=text.substr(0,level_.offset);parts_[1]=text.substr(level_.offset,level_.length);parts_[2]=text.substr(level_.offset+level_.length);}
            else parts_[0]=text;
            int h=0;TTF_SizeUTF8(font,parts_[0].c_str(),&prefixWidth_,&h);
            if(level_.length)TTF_SizeUTF8(font,parts_[1].c_str(),&levelWidth_,&h);
        }
        textures_[0].draw(renderer,font,parts_[0],x,y,255,0,height,TextAlign::Left,normal);
        if(level_.length){
            const SDL_Color color=level_.error?SDL_Color{240,76,76,255}:SDL_Color{255,205,64,255};
            textures_[1].draw(renderer,font,parts_[1],x+prefixWidth_,y,255,0,height,TextAlign::Left,color);
            textures_[2].draw(renderer,font,parts_[2],x+prefixWidth_+levelWidth_,y,255,0,height,TextAlign::Left,normal);
        }
    }
    void clear(){for(auto& texture:textures_)texture.clear();for(auto& part:parts_)part.clear();source_.clear();font_=nullptr;prefixWidth_=levelWidth_=0;level_={};}
private:
    std::array<CenteredText,3> textures_;
    std::array<std::string,3> parts_;
    std::string source_;
    TTF_Font* font_=nullptr;
    LogSeveritySpan level_{};
    int prefixWidth_=0,levelWidth_=0;
};
