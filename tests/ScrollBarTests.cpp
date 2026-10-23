#include "ui/ScrollBar.h"
#include <iostream>
#include <stdexcept>
#include <limits>
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
int main(){try{
    const SDL_Rect track{100,20,4,200};
    require(!ScrollBar::thumb(track,10,10,0).w && !ScrollBar::thumb(track,0,10,0).w,"A fitting/empty view must not show a scrollbar");
    for(const int total:{11,1000,std::numeric_limits<int>::max()}){
        auto first=ScrollBar::thumb(track,total,10,-100),last=ScrollBar::thumb(track,total,10,total);
        require(first.y==track.y && last.y+last.h==track.y+track.h,"Scrollbar must reach both viewport ends and clamp indices");
        require(first.w==track.w && first.h>=10 && first.h<=track.h,"Scrollbar must remain visible for large lists");
        require(ScrollBar::thumb(track,total,10,total/2).y>=first.y,"Middle position moved backwards");
    }
    require(!ScrollBar::thumb({0,0,0,100},20,10,0).w,"Zero-width viewport must remain safe");
    require(ScrollBar::thumb({0,0,3,4},20,10,10).h<=4,"Tiny viewports must not overflow");
    std::cout<<"Scrollbar overflow, window positions, boundary clamps and extreme list sizes passed\n";
}catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
