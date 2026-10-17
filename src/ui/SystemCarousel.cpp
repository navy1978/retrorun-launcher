#include "SystemCarousel.h"
#include "TextRenderer.h"
#include <filesystem>
#include <iostream>
#include <vector>

namespace { constexpr float AnimationSpeed = 9.0f; }

SystemCarousel::SystemCarousel()
    : systems_(nullptr), selectedIndex_(0), animationOffset_(0),
      animationVelocity_(0), titleFont_(nullptr), sideFont_(nullptr),
      smallFont_(nullptr) {}

SystemCarousel::~SystemCarousel()
{
    if (titleFont_) TTF_CloseFont(titleFont_);
    if (sideFont_) TTF_CloseFont(sideFont_);
    if (smallFont_) TTF_CloseFont(smallFont_);
}

bool SystemCarousel::initialize()
{
    const auto path = findFontPath();
    if (path.empty()) {
        std::cerr << "Unable to find a usable system font." << std::endl;
        return false;
    }
    titleFont_ = TTF_OpenFont(path.c_str(), 42);
    sideFont_ = TTF_OpenFont(path.c_str(), 24);
    smallFont_ = TTF_OpenFont(path.c_str(), 18);
    return titleFont_ && sideFont_ && smallFont_;
}

void SystemCarousel::setSystems(const std::vector<System>* systems)
{
    systems_ = systems;
    selectedIndex_ = 0;
    animationOffset_ = animationVelocity_ = 0;
}

void SystemCarousel::previous()
{
    if (!systems_ || systems_->empty()) return;
    selectedIndex_ = wrappedIndex(-1);
    animationOffset_ = -1.0f;
    animationVelocity_ = AnimationSpeed;
}

void SystemCarousel::next()
{
    if (!systems_ || systems_->empty()) return;
    selectedIndex_ = wrappedIndex(1);
    animationOffset_ = 1.0f;
    animationVelocity_ = -AnimationSpeed;
}

void SystemCarousel::update(float dt)
{
    if (animationOffset_ == 0) return;
    const float old = animationOffset_;
    animationOffset_ += animationVelocity_ * dt;
    if ((old < 0 && animationOffset_ >= 0) ||
        (old > 0 && animationOffset_ <= 0)) {
        animationOffset_ = animationVelocity_ = 0;
    }
}

void SystemCarousel::render(SDL_Renderer* r, int w, int h) const
{
    if (!systems_ || systems_->empty()) {
        drawCenteredText(r, titleFont_, "NO SYSTEMS", w/2, h/2);
        return;
    }

    const auto& selected = systems_->at(selectedIndex_);
    const auto& prev = systems_->at(wrappedIndex(-1));
    const auto& next = systems_->at(wrappedIndex(1));
    const float slide = animationOffset_ * static_cast<float>(w) * 0.18f;

    drawCenteredText(r, titleFont_,
        selected.fullName.empty() ? selected.name : selected.fullName,
        static_cast<int>(w/2 + slide), static_cast<int>(h*.38f));

    drawCenteredText(r, sideFont_,
        prev.fullName.empty() ? prev.name : prev.fullName,
        static_cast<int>(w*.18f + slide), static_cast<int>(h*.64f), 110);

    drawCenteredText(r, sideFont_,
        next.fullName.empty() ? next.name : next.fullName,
        static_cast<int>(w*.82f + slide), static_cast<int>(h*.64f), 110);

    drawCenteredText(r, sideFont_, "<", static_cast<int>(w*.08f),
                     static_cast<int>(h*.64f), 180);
    drawCenteredText(r, sideFont_, ">", static_cast<int>(w*.92f),
                     static_cast<int>(h*.64f), 180);

    drawCenteredText(r, smallFont_,
        std::to_string(selectedIndex_ + 1) + " / " + std::to_string(systems_->size()),
        w/2, static_cast<int>(h*.84f), 150);

    drawCenteredText(r, smallFont_, "LEFT / RIGHT   A SELECT   ESC / B EXIT",
                     w/2, static_cast<int>(h*.94f), 100);
}

const System* SystemCarousel::selectedSystem() const
{
    if (!systems_ || systems_->empty()) return nullptr;
    return &systems_->at(selectedIndex_);
}

std::size_t SystemCarousel::wrappedIndex(int offset) const
{
    if (!systems_ || systems_->empty()) return 0;
    int count = static_cast<int>(systems_->size());
    int index = (static_cast<int>(selectedIndex_) + offset) % count;
    if (index < 0) index += count;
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
    for (const auto& p : candidates)
        if (std::filesystem::exists(p)) return p;
    return {};
}
