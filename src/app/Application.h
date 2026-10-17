#pragma once

#include "model/System.h"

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
    void update();
    void render();
    void printSystems() const;

    SDL_Window* window_;
    SDL_Renderer* renderer_;
    bool running_;

    std::vector<System> systems_;
};
