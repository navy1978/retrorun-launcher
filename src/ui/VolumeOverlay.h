#pragma once
#include "TextRenderer.h"
#include "NotificationMotion.h"
#include <array>

class VolumeOverlay
{
public:
    ~VolumeOverlay() { shutdown(); }
    void setThemeColors(const ThemeColors& colors){colors_=colors;clearTextures();}
    void show(int percent, Uint32 now);
    void showBrightness(int percent,Uint32 now);
    bool update(Uint32 now);
    bool visible() const { return motion_.visible(); }
    bool isAnimating() const { return motion_.isAnimating(); }
    void setAnimationsEnabled(bool enabled) { motion_.setAnimationsEnabled(enabled); }
    void render(SDL_Renderer* renderer, int width, int height);
    void clearTextures();
    void shutdown();
private:
    ThemeColors colors_=defaultThemeColors;
    bool initialize();
    bool attemptedFont_ = false, attemptedIcons_ = false;
    int percent_ = 0;
    bool brightness_=false;
    NotificationMotion motion_{1800};
    std::string label_;
    TTF_Font* font_ = nullptr;
    CenteredText text_;
    std::array<SDL_Texture*, 2> icons_{};
};
