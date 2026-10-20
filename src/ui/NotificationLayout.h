#pragma once
#include "ControlHints.h"
#include <algorithm>

// Reserve separate left/right lanes immediately above the controller hints.
struct NotificationLayout {
    int margin,gap,panelWidth,panelHeight,bottom;
    NotificationLayout(int width,int height,int maximumWidth)
        :margin(std::max(12,width/32)),gap(std::max(4,height/120)),
         panelWidth(std::max(1,std::min(maximumWidth,(width-3*margin)/2))),
         panelHeight(52),bottom(height-ControlHints::height-gap) {}
    SDL_Rect panel(int screenWidth,bool right,float hidden=0) const {
        const int offset=static_cast<int>((panelWidth+margin)*hidden);
        return {right?screenWidth-margin-panelWidth+offset:margin-offset,
                bottom-panelHeight,panelWidth,panelHeight};
    }
};
