#pragma once
#include "model/System.h"
#include "ui/GameListView.h"
#include "ui/SystemCarousel.h"
#include "ui/OptionsMenu.h"
#include "launch/LauncherSession.h"
#include <SDL.h>
#include <filesystem>
#include <string>
#include <optional>
#include <vector>

class Application
{
public:
    Application();
    ~Application();

    bool initialize(const std::string& systemsConfigPath);
    void run();
    void setSession(LauncherSession session) { session_ = std::move(session); }
    void restoreSelection(const std::string& system, const std::string& rom);
    std::vector<std::string> takePendingSession() { return std::move(pendingSession_); }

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
    void persistSelection();
    void handleMenuAction(OptionsMenu::Action action);

    SDL_Window* window_;
    SDL_Renderer* renderer_;
    SDL_GameController* controller_;
    bool running_;
    View view_;

    std::filesystem::path configDirectory_;
    std::vector<System> systems_;

    SystemCarousel carousel_;
    GameListView gameList_;
    OptionsMenu optionsMenu_;
    std::optional<LauncherSession> session_;
    std::vector<std::string> pendingSession_;
    std::optional<LauncherSelection> savedSelection_;
};
