#pragma once

#include "model/System.h"

#include <SDL.h>
#include <SDL_ttf.h>

#include <cstddef>
#include <string>
#include <vector>

class SystemCarousel
{
public:
    SystemCarousel();
    ~SystemCarousel();

    bool initialize();
    void setSystems(const std::vector<System>* systems);

    void previous();
    void next();
    void update(float deltaSeconds);
    void render(SDL_Renderer* renderer, int width, int height) const;

private:
    void drawText(
        SDL_Renderer* renderer,
        TTF_Font* font,
        const std::string& text,
        int centerX,
        int centerY,
        Uint8 alpha
    ) const;

    std::size_t wrappedIndex(int offset) const;
    std::string findFontPath() const;

    const std::vector<System>* systems_;
    std::size_t selectedIndex_;

    float animationOffset_;
    float animationVelocity_;

    TTF_Font* titleFont_;
    TTF_Font* sideFont_;
    TTF_Font* smallFont_;
};
