#pragma once
#include <algorithm>
#include "ThemeMetrics.h"

// Window geometry shared by text preparation and rendering; no textures or I/O.
struct GameListWindow {
    int first=0,count=0,drawCount=0,rowHeight=28,gap=3,top=72,bottom=72;
    int thumbTop=0,thumbHeight=0;
    bool overflow=false;
};
inline int gameListContentTop(int height,bool heading){
    return activeThemeMetrics().gameTop>=0?std::max(48,int(height*activeThemeMetrics().gameTop)):sectionContentTop(activeThemeMetrics(),heading);
}
inline int gameListDetailsBottom(int height,int footerHeight){
    return height-footerHeight-std::max(20,activeThemeMetrics().secondary+3)-6;
}
inline int gameListMetadataHeight(){
    return std::max(16,activeThemeMetrics().secondary+5)+12;
}
inline int gameListDescriptionLines(int height){
    return height<300?2:3;
}
inline int gameListDescriptionTop(int height,int footerHeight,int lineHeight=0){
    const int line=lineHeight>0?lineHeight:activeThemeMetrics().secondary+3;
    return gameListDetailsBottom(height,footerHeight)-gameListDescriptionLines(height)*line-12;
}
inline GameListWindow gameListWindow(int height,int footerHeight,int fontHeight,
                                    bool description,int total,int selected,bool heading=true,bool metadata=false,int descriptionLineHeight=0)
{
    GameListWindow layout;layout.gap=activeThemeMetrics().rowGap;layout.top=gameListContentTop(height,heading);
    layout.rowHeight=std::max(activeThemeMetrics().menu<18?24:28,fontHeight+4);
    const int detailsBottom=gameListDetailsBottom(height,footerHeight);
    layout.bottom=std::max(layout.top,description?gameListDescriptionTop(height,footerHeight,descriptionLineHeight):detailsBottom);
    if(metadata){
        const int strip=gameListMetadataHeight()+4;
        const int minimum=layout.top+layout.rowHeight;
        layout.bottom=std::min(layout.bottom,std::max(minimum,layout.bottom-strip));
    }
    const int available=layout.bottom-layout.top;
    layout.count=std::min(total,(available+layout.gap)/(layout.rowHeight+layout.gap));
    if(layout.count<=0)return layout;
    layout.first=std::clamp(selected-layout.count/2,0,total-layout.count);
    layout.drawCount=std::min(total-layout.first,(std::max(0,detailsBottom-layout.top)+layout.gap)/(layout.rowHeight+layout.gap));
    layout.overflow=total>layout.count;
    if(layout.overflow){
        layout.thumbHeight=std::min(available,std::max(layout.rowHeight/2,
            static_cast<int>(static_cast<long long>(available)*layout.count/total)));
        layout.thumbTop=layout.top+static_cast<int>(static_cast<long long>(available-layout.thumbHeight)*layout.first/(total-layout.count));
    }
    return layout;
}
