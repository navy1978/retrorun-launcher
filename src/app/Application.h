#pragma once
#include "model/System.h"
#include "ui/GameListView.h"
#include "ui/SystemCarousel.h"
#include <SDL.h>
#include <filesystem>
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
    enum class View { Systems, Games };

    void processEvents();
    void handleKey(SDL_Keycode key);
    void handleControllerButton(Uint8 button);
    void selectSystem();
    void selectGame();
    void goBack();
    bool createDisplay();
    void destroyDisplay();
    bool launchGame(const System& system, const Game& game);
    void update(float deltaSeconds);
    void render();

    SDL_Window* window_;
    SDL_Renderer* renderer_;
    SDL_GameController* controller_;
    bool running_;
    View view_;

    std::filesystem::path configDirectory_;
    std::vector<System> systems_;

    SystemCarousel carousel_;
    GameListView gameList_;
};
