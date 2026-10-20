#pragma once
#include "platform/DisplaySleep.h"
#include "platform/BrightnessService.h"
#include "platform/StorageTools.h"
#include "ui/ScreenshotView.h"
#include "platform/BatteryMonitor.h"
#include "platform/HapticFeedback.h"
#include "audio/UiSounds.h"
#include "audio/CreditsMusic.h"
#include "IdleTimer.h"
#include "NavigationRepeat.h"
#include "model/System.h"
#include "app/Navigation.h"
#include "ui/ShellView.h"
#include "ui/GameListView.h"
#include "ui/GameListTransition.h"
#include "ui/SystemListView.h"
#include "ui/OptionsMenu.h"
#include "ui/InfoMenu.h"
#include "ui/LogMenu.h"
#include "platform/TimeService.h"
#include "launch/LauncherSession.h"
#include "launch/ScrapeJob.h"
#include "config/LauncherSettings.h"
#include "library/GameLibrary.h"
#include "library/RecentGames.h"
#include "library/FavoriteStore.h"
#include "platform/VolumeFeedback.h"
#include "ui/VolumeOverlay.h"
#include <SDL.h>
#include <filesystem>
#include <string>
#include <optional>
#include <vector>
#include <unordered_map>
#include <chrono>

class Application
{
public:
    Application();
    ~Application();

    bool initialize(const std::string& systemsConfigPath);
    void run();
    void setSession(LauncherSession session) { session_ = std::move(session); }
    void restoreSelection(const std::string& system, const std::string& rom,
                          const std::string& section="systems");
    std::vector<std::string> takePendingSession() { return std::move(pendingSession_); }

private:
    enum class View { Systems, Games };

    void sleepDisplay();
    void beginDisplaySleep(Uint32 now);
    void cancelDisplaySleep();
    void wakeDisplay();
    bool controlsReleased() const;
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
    bool launchGame(const System& system, const Game& game, bool firmwareAcknowledged=false);
    std::optional<std::pair<System,Game>> pendingFirmwareLaunch_;
    void update();
    void render();
    ControlHints::Context footerContext() const;
    void persistSelection();
    LauncherSelection currentSelection() const;
    void handleMenuAction(OptionsMenu::Action action);
    void handleLogAction(LogMenu::Action action);
    void refreshSystems(bool invalidateCache = true);
    void updateSystemGameCount();
    void toggleFavorite();
    void notify(std::string_view message,bool error=false);
    void playUiSound(UiSounds::Cue cue);
    void syncCreditsMusic();
    void openContextMenu();
    std::pair<const System*,const Game*> contextGame() const;
    void loadFavorites();
    void selectFavorite();
    void loadActivity();
    void selectActivity();
    void enterActivity();
    void loadScreenshots(bool refresh = false);
    void prepareStorageRoots();
    void openScripts();
    void openFileManager();
    void showStorageFolder();
    void openAchievements(bool settings);
    void handleUtilityRequest(OptionsMenu::Request request);
    void updateUtilities(Uint32 now);
    enum class Utility { None,Scripts,Roots,Folder,File,Achievements,AchievementsSettings,Cleaning,CleanupResult };
    Utility utility_=Utility::None;
    std::vector<StorageEntry> storageRoots_;
    StorageListing storageListing_;
    std::filesystem::path storageRoot_,storageFolder_;
    MacMetadataCleanup macCleanup_;
    std::size_t cleanupRemoved_=0,cleanupSkipped_=0;
    Uint32 cleanupPolled_=0;

    SDL_Window* window_;
    SDL_Renderer* renderer_;
    SDL_GameController* controller_;
    HapticFeedback hapticFeedback_;
    UiSounds uiSounds_;
    CreditsMusic creditsMusic_;
    bool creditsAudioActive_=false;
    bool startupSoundPending_=true;
    bool running_;
    bool redraw_ = true;
    DisplaySleep displaySleep_;
    BrightnessService brightness_;
    BatteryMonitor batteryMonitor_;
    IdleTimer idle_;
    NavigationRepeat navigationRepeat_;
    bool displaySleeping_=false,wakeGuard_=false;
    bool sleepFadePending_=false;
    Uint32 sleepFadeStarted_=0;
    Uint32 woke_=0;
    bool bootFramebufferCleared_ = false;
    bool firstPresentationReported_ = false;
    std::chrono::steady_clock::time_point initializationStarted_;
    View view_;

    std::filesystem::path configDirectory_;
    std::filesystem::path systemsConfigPath_;
    LauncherSettings settings_;
    std::filesystem::path localeDirectory_;
    std::vector<System> systems_;
    std::vector<System> configuredSystems_;

    Navigation navigation_;
    GameLibrary library_;
    std::unordered_map<std::string,std::size_t> systemGameCounts_;
    bool systemGameCountDirty_=true;
    FavoriteStore favorites_;
    GameListView favoriteList_;
    enum class ActivityPage { Collections, Recent, Screenshots };
    ActivityPage activityPage_=ActivityPage::Collections;
    SystemListView activityMenu_;
    std::vector<System> activityCollections_;
    bool activityMenuInitialized_=false;
    ScreenshotView screenshots_;
    GameListView activityList_;
    System activitySystem_;
    std::vector<std::string> activitySystems_;
    std::vector<RecentGame> activityHistory_;
    bool activityInitialized_=false,activityDirty_=true;
    System favoriteSystem_;
    std::vector<std::string> favoriteSystems_;
    bool favoritesDirty_=true;
    bool favoriteViewInitialized_=false;
    std::unordered_map<std::string, std::string> gameSelections_;
    ShellView shellView_;
    SystemListView systemList_;
    GameListView gameList_;
    GameListTransition gameTransition_;
    OptionsMenu optionsMenu_;
    InfoMenu infoMenu_;
    LogMenu logMenu_;
    TimeService timeService_;
    VolumeFeedback volumeFeedback_;
    VolumeOverlay volumeOverlay_;
    ScrapeJob scrapeJob_;
    Uint32 scrapePolled_ = 0;
    std::optional<LauncherSession> session_;
    std::vector<std::string> pendingSession_;
    std::optional<LauncherSelection> savedSelection_;
};
