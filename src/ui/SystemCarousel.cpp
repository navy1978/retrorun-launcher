#include "SystemCarousel.h"

#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>
#include <vector>

namespace
{
constexpr float AnimationSpeed = 9.0f;
}

SystemCarousel::SystemCarousel()
    : systems_(nullptr),
      selectedIndex_(0),
      animationOffset_(0.0f),
      animationVelocity_(0.0f),
      titleFont_(nullptr),
      sideFont_(nullptr),
      smallFont_(nullptr)
{
}

SystemCarousel::~SystemCarousel()
{
    if (titleFont_) {
        TTF_CloseFont(titleFont_);
    }

    if (sideFont_) {
        TTF_CloseFont(sideFont_);
    }

    if (smallFont_) {
        TTF_CloseFont(smallFont_);
    }
}

bool SystemCarousel::initialize()
{
    const std::string fontPath = findFontPath();

    if (fontPath.empty()) {
        std::cerr << "Unable to find a usable system font." << std::endl;
        return false;
    }

    titleFont_ = TTF_OpenFont(fontPath.c_str(), 42);
    sideFont_ = TTF_OpenFont(fontPath.c_str(), 24);
    smallFont_ = TTF_OpenFont(fontPath.c_str(), 18);

    if (!titleFont_ || !sideFont_ || !smallFont_) {
        std::cerr << "TTF_OpenFont failed: " << TTF_GetError() << std::endl;
        return false;
    }

    return true;
}

void SystemCarousel::setSystems(const std::vector<System>* systems)
{
    systems_ = systems;
    selectedIndex_ = 0;
    animationOffset_ = 0.0f;
    animationVelocity_ = 0.0f;
}

void SystemCarousel::previous()
{
    if (!systems_ || systems_->empty()) {
        return;
    }

    selectedIndex_ = wrappedIndex(-1);
    animationOffset_ = -1.0f;
    animationVelocity_ = AnimationSpeed;
}

void SystemCarousel::next()
{
    if (!systems_ || systems_->empty()) {
        return;
    }

    selectedIndex_ = wrappedIndex(1);
    animationOffset_ = 1.0f;
    animationVelocity_ = -AnimationSpeed;
}

void SystemCarousel::update(float deltaSeconds)
{
    if (animationOffset_ == 0.0f) {
        return;
    }

    const float oldOffset = animationOffset_;
    animationOffset_ += animationVelocity_ * deltaSeconds;

    if ((oldOffset < 0.0f && animationOffset_ >= 0.0f) ||
        (oldOffset > 0.0f && animationOffset_ <= 0.0f)) {
        animationOffset_ = 0.0f;
        animationVelocity_ = 0.0f;
    }
}

void SystemCarousel::render(SDL_Renderer* renderer, int width, int height) const
{
    if (!systems_ || systems_->empty()) {
        drawText(renderer, titleFont_, "NO SYSTEMS", width / 2, height / 2, 255);
        return;
    }

    const System& selected = systems_->at(selectedIndex_);
    const System& previousSystem = systems_->at(wrappedIndex(-1));
    const System& nextSystem = systems_->at(wrappedIndex(1));

    const float slide = animationOffset_ * static_cast<float>(width) * 0.18f;

    drawText(
        renderer,
        titleFont_,
        selected.fullName.empty() ? selected.name : selected.fullName,
        static_cast<int>(width / 2 + slide),
        static_cast<int>(height * 0.38f),
        255
    );

    drawText(
        renderer,
        sideFont_,
        previousSystem.fullName.empty() ? previousSystem.name : previousSystem.fullName,
        static_cast<int>(width * 0.18f + slide),
        static_cast<int>(height * 0.64f),
        110
    );

    drawText(
        renderer,
        sideFont_,
        nextSystem.fullName.empty() ? nextSystem.name : nextSystem.fullName,
        static_cast<int>(width * 0.82f + slide),
        static_cast<int>(height * 0.64f),
        110
    );

    drawText(
        renderer,
        sideFont_,
        "<",
        static_cast<int>(width * 0.08f),
        static_cast<int>(height * 0.64f),
        180
    );

    drawText(
        renderer,
        sideFont_,
        ">",
        static_cast<int>(width * 0.92f),
        static_cast<int>(height * 0.64f),
        180
    );

    const std::string counter =
        std::to_string(selectedIndex_ + 1) + " / " +
        std::to_string(systems_->size());

    drawText(
        renderer,
        smallFont_,
        counter,
        width / 2,
        static_cast<int>(height * 0.84f),
        150
    );

    drawText(
        renderer,
        smallFont_,
        "LEFT / RIGHT   A SELECT   ESC / B EXIT",
        width / 2,
        static_cast<int>(height * 0.94f),
        100
    );
}

void SystemCarousel::drawText(
    SDL_Renderer* renderer,
    TTF_Font* font,
    const std::string& text,
    int centerX,
    int centerY,
    Uint8 alpha
) const
{
    if (!font || text.empty()) {
        return;
    }

    const SDL_Color color = {235, 235, 240, alpha};
    SDL_Surface* surface = TTF_RenderUTF8_Blended(font, text.c_str(), color);

    if (!surface) {
        return;
    }

    SDL_Texture* texture = SDL_CreateTextureFromSurface(renderer, surface);

    if (!texture) {
        SDL_FreeSurface(surface);
        return;
    }

    SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND);
    SDL_SetTextureAlphaMod(texture, alpha);

    SDL_Rect destination = {
        centerX - surface->w / 2,
        centerY - surface->h / 2,
        surface->w,
        surface->h
    };

    SDL_RenderCopy(renderer, texture, nullptr, &destination);

    SDL_DestroyTexture(texture);
    SDL_FreeSurface(surface);
}

std::size_t SystemCarousel::wrappedIndex(int offset) const
{
    if (!systems_ || systems_->empty()) {
        return 0;
    }

    const int count = static_cast<int>(systems_->size());
    int index = static_cast<int>(selectedIndex_) + offset;

    index %= count;

    if (index < 0) {
        index += count;
    }

    return static_cast<std::size_t>(index);
}

std::string SystemCarousel::findFontPath() const
{
    const std::vector<std::string> candidates = {
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/System/Library/Fonts/Supplemental/Arial Unicode.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf"
    };

    for (const std::string& path : candidates) {
        if (std::filesystem::exists(path)) {
            return path;
        }
    }

    return {};
}
