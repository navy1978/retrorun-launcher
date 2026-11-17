#pragma once
#include <string>
#include <string_view>
#include <algorithm>
#include <cmath>
struct ThemeMetrics {
    int heading=24,menu=20,secondary=17,footer=14,log=16,padding=12,rowGap=3;
    float contentInset=-1,rowScale=1,gameTop=-1;
    float illustrationX=-1,illustrationY=-1,illustrationWidth=-1,illustrationHeight=-1;
    std::string font;
};
// Scale raw theme roles once, using logical renderer pixels rather than model IDs.
// Compact handhelds retain a readable floor; higher resolutions scale linearly
// so high-density screens do not end up with tiny fixed-pixel text.
inline ThemeMetrics responsiveThemeMetrics(ThemeMetrics metrics,int width,int height,bool bigger=false){
    const float scale=std::clamp(float(std::min(width,height))/480.f,.9f,3.f);
    const auto rounded=[&](int value,float normal,int floor){return std::max(floor,int(std::lround(value*scale*(bigger?1.f:normal))));};
    const auto ceiling=[&](int value,float normal,int floor){return std::max(floor,int(std::ceil(value*scale*(bigger?1.f:normal))));};
    metrics.heading=rounded(metrics.heading,.84f,16);metrics.menu=rounded(metrics.menu,.89f,14);
    metrics.secondary=ceiling(metrics.secondary,.82f,12);metrics.footer=ceiling(metrics.footer,.82f,10);metrics.log=ceiling(metrics.log,.875f,12);
    const float spacing=std::clamp(float(std::min(width,height))/480.f,.8f,3.f);
    metrics.padding=std::max(8,int(std::lround(metrics.padding*spacing)));
    metrics.rowGap=std::max(2,int(std::lround(metrics.rowGap*spacing)));
    return metrics;
}
inline int navigationHeight(const ThemeMetrics& metrics){return std::max(32,metrics.footer*2+8);}
inline int sectionContentTop(const ThemeMetrics& metrics,bool heading=true){return navigationHeight(metrics)+(heading?metrics.heading+metrics.padding:metrics.padding);}
inline ThemeMetrics& activeThemeMetrics(){static ThemeMetrics value;return value;}
inline bool sameThemeFonts(const ThemeMetrics& a,const ThemeMetrics& b){
    return a.heading==b.heading && a.menu==b.menu && a.secondary==b.secondary && a.footer==b.footer && a.log==b.log && a.font==b.font;
}
