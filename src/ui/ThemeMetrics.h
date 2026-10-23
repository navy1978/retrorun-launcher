#pragma once
#include <string>
struct ThemeMetrics {
    int heading=24,menu=20,secondary=17,footer=14,log=16,padding=12,rowGap=3;
    float contentInset=-1,rowScale=1,gameTop=-1;
    float illustrationX=-1,illustrationY=-1,illustrationWidth=-1,illustrationHeight=-1;
    std::string font;
};
inline ThemeMetrics& activeThemeMetrics(){static ThemeMetrics value;return value;}
inline bool sameThemeFonts(const ThemeMetrics& a,const ThemeMetrics& b){
    return a.heading==b.heading && a.menu==b.menu && a.secondary==b.secondary && a.footer==b.footer && a.log==b.log && a.font==b.font;
}
