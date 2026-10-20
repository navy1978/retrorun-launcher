#pragma once
#include <SDL_ttf.h>
#include <algorithm>
#include <string>
#include <string_view>
#include <vector>

// Wrap at preparation time, including long unbroken filenames/log tokens.
// Older SDL_ttf word wrapping otherwise produces textures wider than the panel.
inline std::vector<std::string> wrapTextLines(TTF_Font* font,std::string_view text,int width,std::size_t limit=4096) {
    std::vector<std::string> lines;
    if(!font || width<=0)return lines;
    for(std::size_t start=0;start<text.size() && lines.size()<limit;){
        const auto newline=text.find('\n',start);
        const auto end=newline==std::string_view::npos?text.size():newline;
        if(start==end){lines.emplace_back();start=end+1;continue;}
        std::size_t low=start,high=std::min(end,start+512),best=start;
        while(high<end && (static_cast<unsigned char>(text[high])&0xc0)==0x80)--high;
        // Binary search byte boundaries, then move to complete UTF-8 characters.
        const auto finish=high;
        while(low<high){
            auto mid=low+(high-low+1)/2;
            while(mid<finish && (static_cast<unsigned char>(text[mid])&0xc0)==0x80)++mid;
            if(mid>high)mid=high;
            while(mid>start && mid<text.size() && (static_cast<unsigned char>(text[mid])&0xc0)==0x80)--mid;
            if(mid<=low)break;
            int w=0,h=0;const std::string part(text.substr(start,mid-start));
            if(TTF_SizeUTF8(font,part.c_str(),&w,&h)==0 && w<=width){best=mid;low=mid;}
            else high=mid-1;
        }
        if(best==start){best=start+1;while(best<end && (static_cast<unsigned char>(text[best])&0xc0)==0x80)++best;}
        if(best<end){const auto space=text.substr(start,best-start).find_last_of(" \t");if(space!=std::string_view::npos && space>(best-start)/2)best=start+space+1;}
        lines.emplace_back(text.substr(start,best-start));
        start=best;if(start==end && newline!=std::string_view::npos)++start;
    }
    return lines;
}
