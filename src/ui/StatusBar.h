#pragma once
#include "platform/DeviceStatus.h"
#include <SDL.h>
#include <SDL_ttf.h>
#include <array>
#include <string>

class StatusBar {
public:
    ~StatusBar() { shutdown(); }
    bool initialize();
    bool update(Uint32 now);
    void render(SDL_Renderer* renderer, int width);
    void clearTextures();
    void shutdown();
private:
    void label(SDL_Renderer* renderer, int slot, const std::string& value, int x, int y);
    DeviceStatus status_;
    TTF_Font* font_ = nullptr;
    std::array<SDL_Texture*, 3> icons_{};
    std::array<SDL_Texture*, 3> labels_{};
    std::array<std::string, 3> values_{};
    std::string battery_ = "--%", wifi_ = "Offline", clock_ = "--:--";
    Uint32 sampled_ = 0, timed_ = 0;
    bool first_ = true, iconsAttempted_ = false;
};
