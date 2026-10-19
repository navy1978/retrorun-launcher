#pragma once
#include "TextRenderer.h"
#include <array>

class VolumeOverlay
{
public:
    ~VolumeOverlay() { shutdown(); }
    void show(int percent, Uint32 now);
    bool update(Uint32 now);
    bool visible() const { return visible_; }
    void render(SDL_Renderer* renderer, int width, int height);
    void clearTextures();
    void shutdown();
private:
    bool initialize();
    bool visible_ = false, attemptedFont_ = false, attemptedIcons_ = false;
    int percent_ = 0;
    Uint32 shown_ = 0;
    std::string label_;
    TTF_Font* font_ = nullptr;
    CenteredText text_;
    std::array<SDL_Texture*, 2> icons_{};
};
