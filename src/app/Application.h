#pragma once

#include <SDL.h>

class Application
{
public:
    Application();
    ~Application();

    bool initialize();
    void run();

private:
    void processEvents();
    void update();
    void render();

    SDL_Window* window_;
    SDL_Renderer* renderer_;
    bool running_;
};
