#pragma once
#include <SDL.h>

// Native theme semantic colors; default members keep older palettes compatible.
// Focus is navigation; active is acknowledged/applied state. Views accept a replacement
// palette without owning theme selection, loading files or parsing XML.
struct ThemeColors {
    SDL_Color text{235,235,240,255};
    SDL_Color label{145,145,150,255};
    SDL_Color heading{230,0,30,255};
    SDL_Color focus{195,0,25,255};
    SDL_Color active{255,205,64,255}; // Exact existing Favorites gold (#FFCD40).
    SDL_Color disabled{145,145,150,255};
    SDL_Color panel{24,24,28,255};
    SDL_Color row{30,30,30,255};
    SDL_Color separator{55,55,60,255};
    SDL_Color background{18,18,22,255};
    SDL_Color selectedRow{25,24,29,255};
    SDL_Color overlay{12,12,16,255};
    SDL_Color track{65,65,70,255};
};
inline constexpr ThemeColors defaultThemeColors{};
inline bool sameColor(SDL_Color a,SDL_Color b){return a.r==b.r && a.g==b.g && a.b==b.b && a.a==b.a;}
