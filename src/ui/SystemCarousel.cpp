#include "SystemCarousel.h"
#include "TextRenderer.h"
#include <filesystem>
#include <iostream>
#include <vector>

namespace { constexpr float AnimationSpeed = 9.0f; }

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
    shutdown();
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
    animationOffset_ = 0.0f;
    animationVelocity_ = 0.0f;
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

void SystemCarousel::update(float deltaSeconds)
{
    if (animationOffset_ == 0.0f) return;

    const float old = animationOffset_;
    animationOffset_ += animationVelocity_ * deltaSeconds;

    if ((old < 0.0f && animationOffset_ >= 0.0f) ||
        (old > 0.0f && animationOffset_ <= 0.0f)) {
        animationOffset_ = 0.0f;
        animationVelocity_ = 0.0f;
    }
}

void SystemCarousel::render(
    SDL_Renderer* renderer, int width, int height) const
{
    if (!systems_ || systems_->empty()) {
        drawCenteredText(
            renderer, titleFont_, "NO SYSTEMS",
            width / 2, height / 2);
        return;
    }

    const auto& selected = systems_->at(selectedIndex_);
    const auto& previous = systems_->at(wrappedIndex(-1));
    const auto& next = systems_->at(wrappedIndex(1));

    const float slide =
        animationOffset_ * static_cast<float>(width) * 0.18f;

    drawCenteredText(
        renderer,
        titleFont_,
        selected.fullName.empty() ? selected.name : selected.fullName,
        static_cast<int>(width / 2 + slide),
        static_cast<int>(height * 0.38f));

    drawCenteredText(
        renderer,
        sideFont_,
        previous.fullName.empty() ? previous.name : previous.fullName,
        static_cast<int>(width * 0.18f + slide),
        static_cast<int>(height * 0.64f),
        110);

    drawCenteredText(
        renderer,
        sideFont_,
        next.fullName.empty() ? next.name : next.fullName,
        static_cast<int>(width * 0.82f + slide),
        static_cast<int>(height * 0.64f),
        110);

    drawCenteredText(
        renderer, sideFont_, "<",
        static_cast<int>(width * 0.08f),
        static_cast<int>(height * 0.64f), 180);

    drawCenteredText(
        renderer, sideFont_, ">",
        static_cast<int>(width * 0.92f),
        static_cast<int>(height * 0.64f), 180);

    drawCenteredText(
        renderer, smallFont_,
        std::to_string(selectedIndex_ + 1) + " / " +
        std::to_string(systems_->size()),
        width / 2,
        static_cast<int>(height * 0.84f), 150);

    drawCenteredText(
        renderer, smallFont_,
        "LEFT / RIGHT   A SELECT   ESC / B EXIT",
        width / 2,
        static_cast<int>(height * 0.94f), 100);
}

const System* SystemCarousel::selectedSystem() const
{
    if (!systems_ || systems_->empty()) return nullptr;
    return &systems_->at(selectedIndex_);
}

bool SystemCarousel::selectSystem(const std::string& name)
{
    if (!systems_) return false;
    for (std::size_t i = 0; i < systems_->size(); ++i) {
        if ((*systems_)[i].name == name) {
            selectedIndex_ = i;
            animationOffset_ = animationVelocity_ = 0.0f;
            return true;
        }
    }
    return false;
}

std::size_t SystemCarousel::wrappedIndex(int offset) const
{
    if (!systems_ || systems_->empty()) return 0;

    const int count = static_cast<int>(systems_->size());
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
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/liberation/LiberationSans-Regular.ttf"
    };

    for (const auto& path : candidates) {
        if (std::filesystem::exists(path)) return path;
    }

    return {};
}

void SystemCarousel::shutdown()
{
    if (titleFont_) {
        TTF_CloseFont(titleFont_);
        titleFont_ = nullptr;
    }

    if (sideFont_) {
        TTF_CloseFont(sideFont_);
        sideFont_ = nullptr;
    }

    if (smallFont_) {
        TTF_CloseFont(smallFont_);
        smallFont_ = nullptr;
    }
}
