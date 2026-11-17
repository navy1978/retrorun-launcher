#pragma once
#include <algorithm>
#include "ThemeMetrics.h"

// Window geometry shared by text preparation and rendering; no textures or I/O.
struct GameListWindow {
    int first=0,count=0,rowHeight=28,gap=3,top=72,bottom=72;
    int thumbTop=0,thumbHeight=0;
    bool overflow=false;
};
inline int gameListContentTop(int height,bool heading){
    return activeThemeMetrics().gameTop>=0?std::max(48,int(height*activeThemeMetrics().gameTop)):sectionContentTop(activeThemeMetrics(),heading);
}
inline GameListWindow gameListWindow(int height,int footerHeight,int fontHeight,
                                    bool description,int total,int selected,bool heading=true)
{
    GameListWindow layout;layout.gap=activeThemeMetrics().rowGap;layout.top=gameListContentTop(height,heading);
    layout.rowHeight=std::max(activeThemeMetrics().menu<18?24:28,fontHeight+4);
    const int reserve=description?std::max(64,height/5):0;
    layout.bottom=std::max(layout.top,height-footerHeight-std::max(20,activeThemeMetrics().secondary+3)-6-reserve);
    const int available=layout.bottom-layout.top;
    layout.count=std::min(total,(available+layout.gap)/(layout.rowHeight+layout.gap));
    if(layout.count<=0)return layout;
    layout.first=std::clamp(selected-layout.count/2,0,total-layout.count);
    layout.overflow=total>layout.count;
    if(layout.overflow){
        layout.thumbHeight=std::min(available,std::max(layout.rowHeight/2,
            static_cast<int>(static_cast<long long>(available)*layout.count/total)));
        layout.thumbTop=layout.top+static_cast<int>(static_cast<long long>(available-layout.thumbHeight)*layout.first/(total-layout.count));
    }
    return layout;
}
