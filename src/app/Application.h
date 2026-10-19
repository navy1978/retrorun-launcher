#pragma once
#include "model/System.h"
#include "app/Navigation.h"
#include "ui/ShellView.h"
#include "ui/GameListView.h"
#include "ui/SystemListView.h"
#include "ui/OptionsMenu.h"
#include "ui/InfoMenu.h"
#include "launch/LauncherSession.h"
#include "launch/ScrapeJob.h"
#include "config/LauncherSettings.h"
#include "library/GameLibrary.h"
#include "platform/VolumeFeedback.h"
#include "ui/VolumeOverlay.h"
#include <SDL.h>
#include <filesystem>
#include <string>
#include <optional>
#include <vector>
#include <unordered_map>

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

    void processEvents(int timeoutMs = 0);
    void handleKey(SDL_Keycode key);
    void handleControllerButton(Uint8 button);
    void selectSystem();
    void switchGameSystem(int direction);
    void rememberGameSelection();
    void selectGame();
    void goBack();
    bool createDisplay();
    void destroyDisplay();
    bool launchGame(const System& system, const Game& game);
    void update();
    void render();
    void persistSelection();
    void handleMenuAction(OptionsMenu::Action action);
    void refreshSystems(bool invalidateCache = true);

    SDL_Window* window_;
    SDL_Renderer* renderer_;
    SDL_GameController* controller_;
    bool running_;
    bool redraw_ = true;
    bool bootFramebufferCleared_ = false;
    View view_;

    std::filesystem::path configDirectory_;
    std::filesystem::path systemsConfigPath_;
    LauncherSettings settings_;
    std::vector<System> systems_;
    std::vector<System> configuredSystems_;

    Navigation navigation_;
    GameLibrary library_;
    std::unordered_map<std::string, std::string> gameSelections_;
    ShellView shellView_;
    SystemListView systemList_;
    GameListView gameList_;
    OptionsMenu optionsMenu_;
    InfoMenu infoMenu_;
    VolumeFeedback volumeFeedback_;
    VolumeOverlay volumeOverlay_;
    ScrapeJob scrapeJob_;
    Uint32 scrapePolled_ = 0;
    std::optional<LauncherSession> session_;
    std::vector<std::string> pendingSession_;
    std::optional<LauncherSelection> savedSelection_;
};
