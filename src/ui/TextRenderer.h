#pragma once
#include <SDL.h>
#include <SDL_ttf.h>
#include <string>
#include <string_view>
#include <algorithm>
#include "ThemeColors.h"
#include "TextMotion.h"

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
        text_.clear();viewWidth_=-1;viewHeight_=-1;
    }

    void draw(SDL_Renderer* renderer, TTF_Font* font, std::string_view text,
              int centerX, int centerY, Uint8 alpha = 255, int maxWidth = 0, int maxHeight = 0, TextAlign align = TextAlign::Center,
              SDL_Color color = defaultThemeColors.text, Uint32 now = SDL_GetTicks(), bool loop = true) {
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
        if(viewWidth_!=maxWidth || viewHeight_!=maxHeight){viewWidth_=maxWidth;viewHeight_=maxHeight;started_=now;}
        SDL_SetTextureAlphaMod(texture_, alpha);
        // Keep native glyph pixels. Overflow is a viewport, never a font scale.
        const int w=maxWidth>0?std::min(width_,maxWidth):width_;
        const int h=maxHeight>0?std::min(height_,maxHeight):height_;
        if(w<=0 || h<=0)return;
        const int x=align==TextAlign::Left?centerX:align==TextAlign::Right?centerX-w:centerX-w/2;
        SDL_Rect source{0,(height_-h)/2,w,h},destination{x,centerY-h/2,w,h};
        if(width_>w){
            const auto motion=TextMotion::position(width_-w,now-started_,28,loop);
            source.x=motion.offset;
            if(motion.delay)TextMotion::request(now,motion.delay);
        }
        SDL_RenderCopy(renderer,texture_,&source,&destination);
    }
private:
    SDL_Texture* texture_ = nullptr;
    TTF_Font* font_ = nullptr;
    std::string text_;
    int width_ = 0, height_ = 0;
    SDL_Color color_{};
    int viewWidth_=-1,viewHeight_=-1;
    Uint32 started_=0;
};
