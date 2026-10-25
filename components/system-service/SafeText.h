#pragma once
#include <string>
#include <string_view>
namespace service_text {
// Strict UTF-8 for data crossing the XML/SDL text boundary, with no allocation
// on validation. Reject overlong encodings, surrogate code points and XML's
// forbidden U+FFFE/U+FFFF rather than repeatedly rasterizing invalid labels.
inline std::size_t character(std::string_view text){
 if(text.empty())return 0;const auto first=static_cast<unsigned char>(text[0]);if(first<128)return 1;
 const int count=first>=0xc2 && first<=0xdf?2:first>=0xe0 && first<=0xef?3:first>=0xf0 && first<=0xf4?4:0;
 if(!count || text.size()<static_cast<std::size_t>(count))return 0;
 unsigned value=first&((1U<<(7-count))-1);
 for(int i=1;i<count;++i){const auto next=static_cast<unsigned char>(text[i]);if((next&0xc0)!=0x80)return 0;value=(value<<6)|(next&63);}
 if((count==2 && value<0x80) || (count==3 && value<0x800) || (count==4 && value<0x10000) || (value>=0xd800 && value<=0xdfff) || value>0x10ffff || value==0xfffe || value==0xffff)return 0;
 return static_cast<std::size_t>(count);
}
inline bool validUtf8(std::string_view text){while(!text.empty()){const auto size=character(text);if(!size)return false;text.remove_prefix(size);}return true;}
inline std::string printableUtf8(std::string_view text){std::string out;out.reserve(text.size());while(!text.empty()){const auto size=character(text);if(size){out.append(text.substr(0,size));text.remove_prefix(size);}else{out+='?';text.remove_prefix(1);}}return out;}
}
