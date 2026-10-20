#pragma once
#include <SDL.h>

// Current native theme's semantic text colors. Views accept a replacement
// palette without owning theme selection, loading files or parsing XML.
struct ThemeColors {
    SDL_Color text{235,235,240,255};
    SDL_Color label{145,145,150,255};
    SDL_Color heading{230,0,30,255};
};
inline constexpr ThemeColors defaultThemeColors{};
inline bool sameColor(SDL_Color a,SDL_Color b){return a.r==b.r && a.g==b.g && a.b==b.b && a.a==b.a;}
