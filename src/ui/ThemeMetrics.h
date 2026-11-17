#pragma once
#include <string>
#include <string_view>
#include <algorithm>
struct ThemeMetrics {
    int heading=24,menu=20,secondary=17,footer=14,log=16,padding=12,rowGap=3;
    float contentInset=-1,rowScale=1,gameTop=-1;
    float illustrationX=-1,illustrationY=-1,illustrationWidth=-1,illustrationHeight=-1;
    std::string font;
};
inline ThemeMetrics themeMetricsForDevice(ThemeMetrics metrics,std::string_view device){
    if(device=="RG351P"){
        metrics.heading=std::max(16,metrics.heading-2);metrics.menu=std::max(14,metrics.menu-2);
        metrics.secondary=std::max(12,metrics.secondary-1);metrics.footer=std::max(10,metrics.footer-1);metrics.log=std::max(12,metrics.log-1);
    }
    return metrics;
}
inline ThemeMetrics& activeThemeMetrics(){static ThemeMetrics value;return value;}
inline bool sameThemeFonts(const ThemeMetrics& a,const ThemeMetrics& b){
    return a.heading==b.heading && a.menu==b.menu && a.secondary==b.secondary && a.footer==b.footer && a.log==b.log && a.font==b.font;
}
