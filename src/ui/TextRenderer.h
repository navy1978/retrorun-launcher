#pragma once
#include <SDL.h>
#include <SDL_ttf.h>
#include <string>
#include <string_view>
#include <algorithm>
#include "ThemeColors.h"

enum class TextAlign { Center, Left, Right };

// One bounded cache entry per visible label; textures belong to the renderer.
class CenteredText {
public:
    ~CenteredText() { clear(); }
    CenteredText() = default;
    CenteredText(const CenteredText&) = delete;
    CenteredText& operator=(const CenteredText&) = delete;

    void clear() {
        SDL_DestroyTexture(texture_);
        texture_ = nullptr;
        font_ = nullptr;
        text_.clear();
    }

    void draw(SDL_Renderer* renderer, TTF_Font* font, std::string_view text,
              int centerX, int centerY, Uint8 alpha = 255, int maxWidth = 0, int maxHeight = 0, TextAlign align = TextAlign::Center,
              SDL_Color color = defaultThemeColors.text) {
        if (!font || text.empty()) return;
        if (!texture_ || font_ != font || std::string_view(text_) != text || !sameColor(color_,color)) {
            clear();
            text_.assign(text);
            SDL_Surface* surface = TTF_RenderUTF8_Blended(font, text_.c_str(), color);
            if (!surface) return;
            width_ = surface->w; height_ = surface->h;
            texture_ = SDL_CreateTextureFromSurface(renderer, surface);
            SDL_FreeSurface(surface);
            if (!texture_) return;
            SDL_SetTextureBlendMode(texture_, SDL_BLENDMODE_BLEND);
            font_ = font;
            color_=color;
        }
        SDL_SetTextureAlphaMod(texture_, alpha);
        float scale = maxWidth > 0 ? std::min(1.0f, static_cast<float>(maxWidth)/width_) : 1.0f;
        if (maxHeight > 0) scale=std::min(scale,static_cast<float>(maxHeight)/height_);
        const int w = static_cast<int>(width_*scale), h = static_cast<int>(height_*scale);
        const int x=align==TextAlign::Left?centerX:align==TextAlign::Right?centerX-w:centerX-w/2;
        SDL_Rect dst{x, centerY-h/2, w, h};
        SDL_RenderCopy(renderer, texture_, nullptr, &dst);
    }
private:
    SDL_Texture* texture_ = nullptr;
    TTF_Font* font_ = nullptr;
    std::string text_;
    int width_ = 0, height_ = 0;
    SDL_Color color_{};
};
