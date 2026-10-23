#pragma once
#include <SDL.h>
#include "UiStyle.h"
#include <algorithm>

// Shared geometry for START's action rows and SELECT's read-only information.
struct QuickOverlayLayout {
    static inline int& fontSize=UiStyle::menu;
    int width,left,titleY,footerY,rowTop,rowHeight;
    QuickOverlayLayout(int screenWidth,int screenHeight)
        : width(std::max(1,screenWidth-2*std::max(8,screenWidth/40)-2*UiStyle::padding)),left((screenWidth-width)/2),
          titleY(screenHeight/5),footerY(screenHeight*9/10),
          rowTop(screenHeight*28/100),rowHeight(std::max(UiStyle::menu+8,std::min(32,screenHeight/12))) {}
    int visibleRows(int screenHeight,int footerHeight,int maximum) const {
        return std::max(1,std::min(maximum,(screenHeight-footerHeight-rowTop-UiStyle::padding)/(rowHeight+UiStyle::rowGap)));
    }
    SDL_Rect panel(int rows,int screenHeight,int footerHeight) const {
        const int padding=UiStyle::padding,top=titleY-rowHeight;
        const int bottom=std::min(screenHeight-footerHeight-8,row(std::max(0,rows-1)).y+rowHeight+padding);
        return {left-padding,top,width+2*padding,std::max(1,bottom-top)};
    }
    SDL_Rect row(int index) const { return {left,rowTop+index*(rowHeight+UiStyle::rowGap),width,rowHeight}; }
    struct InfoColumns { SDL_Rect icon; int labelX,labelWidth,valueRight,valueWidth; };
    InfoColumns infoColumns(int index) const {
        const auto card=row(index);
        const int padding=std::max(2,std::min(10,card.w/20));
        const int iconSize=std::max(1,std::min(24,card.h-6));
        const int gap=std::max(2,padding/2);
        const int labelX=card.x+padding+iconSize+gap;
        const int available=std::max(2,card.x+card.w-padding-labelX);
        const int labelWidth=std::max(1,(available-gap)*42/100);
        return {{card.x+padding,card.y+(card.h-iconSize)/2,iconSize,iconSize},
            labelX,labelWidth,card.x+card.w-padding,std::max(1,available-gap-labelWidth)};
    }
    SDL_Rect confirmationButton(int side,int longestTextWidth) const {
        const int gap=UiStyle::padding,buttonWidth=std::clamp(longestTextWidth+2*UiStyle::padding,1,std::max(1,(width-gap)/2));
        const int first=left+(width-2*buttonWidth-gap)/2;
        return {first+side*(buttonWidth+gap),rowTop,buttonWidth,rowHeight};
    }
};
