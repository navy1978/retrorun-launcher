#pragma once
#include <SDL.h>
#include <SDL_ttf.h>
#include <string>

inline void drawCenteredText(
    SDL_Renderer* renderer,
    TTF_Font* font,
    const std::string& text,
    int centerX,
    int centerY,
    Uint8 alpha = 255)
{
    if (!font || text.empty()) return;

    SDL_Color color{235, 235, 240, alpha};
    SDL_Surface* surface =
        TTF_RenderUTF8_Blended(font, text.c_str(), color);

    if (!surface) return;

    SDL_Texture* texture =
        SDL_CreateTextureFromSurface(renderer, surface);

    if (!texture) {
        SDL_FreeSurface(surface);
        return;
    }

    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    SDL_SetTextureAlphaMod(texture, alpha);

    SDL_Rect dst{
        centerX - surface->w / 2,
        centerY - surface->h / 2,
        surface->w,
        surface->h
    };

    SDL_RenderCopy(renderer, texture, nullptr, &dst);
    SDL_DestroyTexture(texture);
    SDL_FreeSurface(surface);
}
