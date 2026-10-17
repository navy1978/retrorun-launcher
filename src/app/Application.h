#pragma once

#include "model/System.h"
#include "ui/SystemCarousel.h"

#include <SDL.h>

#include <string>
#include <vector>

class Application
{
public:
    Application();
    ~Application();

    bool initialize(const std::string& systemsConfigPath);
    void run();

private:
    void processEvents();
    void handleKey(SDL_Keycode key);
    void handleControllerButton(Uint8 button);
    void update(float deltaSeconds);
    void render();

    SDL_Window* window_;
    SDL_Renderer* renderer_;
    SDL_GameController* controller_;
    bool running_;

    std::vector<System> systems_;
    SystemCarousel carousel_;
};
