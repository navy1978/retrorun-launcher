#pragma once
#include <SDL.h>
#include <algorithm>

// Shared geometry for START's action rows and SELECT's read-only information.
struct QuickOverlayLayout {
    static constexpr int fontSize=21;
    int width,left,titleY,footerY,rowTop,rowHeight;
    QuickOverlayLayout(int screenWidth,int screenHeight)
        : width(std::max(1,std::min(400,screenWidth-32))),left((screenWidth-width)/2),
          titleY(screenHeight/5),footerY(screenHeight*9/10),
          rowTop(screenHeight*28/100),rowHeight(std::min(32,screenHeight/12)) {}
    SDL_Rect row(int index) const { return {left,rowTop+index*(rowHeight+3),width,rowHeight}; }
    SDL_Rect confirmationButton(int side) const {
        const int gap=std::max(1,width/20),buttonWidth=std::max(1,(width-gap)/2);
        return {left+side*(buttonWidth+gap),rowTop,buttonWidth,rowHeight};
    }
};
