#include "ui/UiViewport.h"
#include "model/DeviceControls.h"
#include "platform/CompanionExecutable.h"
#include "ui/SelectionLight.h"
#include "ui/ThemeFont.h"
#include "../../components/system-service/archive/PreviewCache.h"
#include "Application.h"
#include "library/FavoriteCollection.h"
#include "library/RecentCollection.h"
#include "config/RetroRunMedia.h"
#include <ctime>
#include "i18n/Messages.h"
#include "config/ESSystemsParser.h"
#include "config/SharedRuntimeConfig.h"
#include "library/RomScanner.h"
#include "library/SystemOrder.h"
#include "launch/GameLauncher.h"
#include "launch/LaunchPreparation.h"
#include "launch/SystemActions.h"
#include "platform/DisplayHandoff.h"
#include "platform/EventWait.h"
#include "launch/FirmwareCheck.h"
#include "ui/ThemeAssets.h"
#include <SDL_ttf.h>
#include <SDL_image.h>
#include <iostream>
#include <filesystem>
#include <algorithm>
#include <chrono>
#include <limits>

Application::Application()
    : window_(nullptr),
      renderer_(nullptr),
      controller_(nullptr),
      running_(false),
      view_(View::Systems)
{
}

Application::~Application()
{
    vintage::worker().stop();
    displaySleep_.resume();
    scrapeJob_.stop();
    arcadeCheckJob_.stop();serviceJob_.stop();diagnosticTone_.stop();textEntry_.shutdown();
    volumeFeedback_.close();
    backgroundMusic_.stop();
    uiSounds_.shutdown();
    volumeOverlay_.shutdown();
    shellView_.shutdown();
    infoMenu_.shutdown();
    logMenu_.shutdown();
    optionsMenu_.shutdown();
    screenshots_.shutdown();
    activityMenu_.shutdown();
    portsList_.shutdown();
    demoSceneList_.shutdown();
    freeGamesList_.shutdown();
    activityList_.shutdown();
    favoriteList_.shutdown();
    gameList_.shutdown();
    systemList_.shutdown();
    hapticFeedback_.shutdown();

    if (controller_) {
        SDL_GameControllerClose(controller_);
        controller_ = nullptr;
    }

    destroyDisplay();

    IMG_Quit();
    TTF_Quit();
    SDL_Quit();
}

bool Application::initialize(
    const std::string& systemsConfigPath)
{
    initializationStarted_=std::chrono::steady_clock::now();
    try {
        ESSystemsParser parser;
        configuredSystems_ = parser.parse(systemsConfigPath);
        systemsConfigPath_ = std::filesystem::absolute(systemsConfigPath);
        originalSystemsConfigPath_=systemsConfigPath_;baseSystems_=configuredSystems_;

        configDirectory_ =
            std::filesystem::absolute(
                std::filesystem::path(systemsConfigPath))
                .parent_path();
    } catch (const std::exception& exception) {
        std::cerr << exception.what() << std::endl;
        return false;
    }

    std::cout << "RetroRun Launcher" << std::endl;
    std::cout << "Loaded " << configuredSystems_.size()
              << " systems" << std::endl;

    if (SDL_Init(
            SDL_INIT_VIDEO |
            SDL_INIT_GAMECONTROLLER) != 0) {
        std::cerr << "SDL_Init failed: "
                  << SDL_GetError() << std::endl;
        return false;
    }

    if (IMG_Init(IMG_INIT_PNG | IMG_INIT_JPG) == 0) {
        std::cerr << "IMG_Init failed: "
                  << IMG_GetError() << std::endl;
        return false;
    }

    vintage::worker().setWakeEvent(SDL_RegisterEvents(1));
    if (TTF_Init() != 0) {
        std::cerr << "TTF_Init failed: "
                  << TTF_GetError() << std::endl;
        return false;
    }

    if (!createDisplay()) return false;

    if (!systemList_.initialize() ||
        !gameList_.initialize() || !shellView_.initialize()) {
        return false;
    }

    systemList_.configureConsoleArtwork(defaultThemeDirectory());

    const char* effects=SDL_getenv("RETRORUN_SYSTEM_ANIMATIONS");
    settings_.systemAnimations=effects && std::string(effects)=="1";
    try {
        settings_=LauncherSettings::load(configDirectory_/"launcher.xml",settings_.systemAnimations);
    } catch (const std::exception& error) {
        std::cerr << "Cannot load launcher settings: " << error.what() << std::endl;
    }
    char* localeBase=SDL_GetBasePath();
    const auto executable=std::filesystem::path(localeBase?localeBase:".");
    SDL_free(localeBase);
    coreServiceExecutable_=companionExecutable(executable,"retrorun-core-manager");
    libraryServiceExecutable_=companionExecutable(executable,"retrorun-library-service");
    systemServiceExecutable_=companionExecutable(executable,"retrorun-system-service");
    for (const auto& path : {executable/"resources/locale", executable/"../resources/locale",
            std::filesystem::path("/usr/share/retrorun-launcher/locale")}) {
        if (std::filesystem::is_directory(path)) { localeDirectory_=path; break; }
    }
    Messages::select("en",localeDirectory_);
    if (!Messages::select(settings_.language,localeDirectory_))
        std::cerr << "Language catalog unavailable; using English\n";
    displaySleep_.initialize();
    brightness_.initialize();
    try{if(brightness_.supported())brightnessFeedback_=brightness_.percent();}catch(...){}
    if (displaySleep_.supported() && !displaySleep_.recover()) std::cerr<<"Cannot restore display power at startup\n";
    idle_.reset(SDL_GetTicks());
    applyAnimationSettings();
    optionsMenu_.setMetadataVisible(settings_.showMetadata);
    optionsMenu_.setSystemNames(settings_.systemNames);systemList_.setSystemNames(settings_.systemNames);
    optionsMenu_.setCoverStyle(settings_.coverStyle);
    infoMenu_.setCoverStyle(settings_.coverStyle);
    optionsMenu_.setTransition(settings_.systemTransition);
    optionsMenu_.setSleepMinutes(settings_.sleepMinutes);
    optionsMenu_.setSwapMenuAB(settings_.swapMenuAB);
    shellView_.setSwapMenuAB(settings_.swapMenuAB);
    optionsMenu_.setUiSoundsEnabled(settings_.uiSounds);
    optionsMenu_.setMusicSettings(settings_.backgroundMusic,settings_.musicVolume,settings_.preferUserMusic);
    optionsMenu_.setVibrationEnabled(settings_.notificationVibration);
    fontSize_=LauncherSettings::loadFontSize(configDirectory_/"launcher.xml");optionsMenu_.setFontSize(fontSize_);
    // Every library shares the footer breadcrumb and the same artwork geometry.
    for(auto* list : {&gameList_,&favoriteList_,&activityList_,&demoSceneList_,&freeGamesList_,&portsList_})
        list->setSectionHeadingVisible(false);
    screenEffect_=LauncherSettings::loadScreenEffect(configDirectory_/"launcher.xml");optionsMenu_.setScreenEffect(screenEffect_);
    frontendTheme_=LauncherSettings::loadFrontendTheme(configDirectory_/"launcher.xml");
    try{applyNativeTheme(NativeThemeRepository(defaultThemeDirectory().parent_path(),configDirectory_/"themes").load(settings_.nativeTheme));}
    catch(const std::exception& error){std::cerr<<"Theme unavailable, using default: "<<error.what()<<'\n';applyNativeTheme({});}
    uiSounds_.initialize(defaultThemeDirectory()/"sounds");
    uiSounds_.setVolume(settings_.effectsVolume);
    optionsMenu_.setEffectsVolume(settings_.effectsVolume);
    if (!uiSounds_.setEnabled(settings_.uiSounds,!backgroundMusic_.playing())) std::cerr<<"UI sounds unavailable: "<<SDL_GetError()<<'\n';
    systemList_.setTransition(settings_.systemTransition);
    gameList_.setMetadataVisible(settings_.showMetadata);
    gameList_.setCoverStyle(settings_.coverStyle);
    favoriteList_.setMetadataVisible(settings_.showMetadata);
    favoriteList_.setCoverStyle(settings_.coverStyle);

    try { favorites_.load(configDirectory_/"favorites.xml"); }
    catch (const std::exception& error) { std::cerr << "Cannot load favorites: " << error.what() << std::endl; }
    gameList_.setFavoriteResolver([this](const Game& game) {
        const auto* system=gameList_.system();
        return system && favorites_.isFavorite(system->name,game);
    });
    activityCollections_.resize(3);
    activityCollections_[0].name="auto-lastplayed";activityCollections_[0].fullName="Last played";
    activityCollections_[1].name="imageviewer";activityCollections_[1].fullName="Screenshots";
    activityCollections_[2].name="auto-retroachievements";activityCollections_[2].fullName="RetroAchievements";
    activityMenu_.setSystems(&activityCollections_);
    screenshots_.setClockStyle(settings_.clock24Hour,settings_.dateFormat);
    activitySystem_.name="activity";
    activityList_.setCollectionMode();
    activityList_.setMetadataVisible(settings_.showMetadata);
    activityList_.setCoverStyle(settings_.coverStyle);
    freeGamesList_.setCoverStyle(settings_.coverStyle);demoSceneList_.setCoverStyle(settings_.coverStyle);portsList_.setCoverStyle(settings_.coverStyle);
    activityList_.setArtworkSystemResolver([this](std::size_t index)->std::string_view {
        return index<activitySystems_.size()?std::string_view(activitySystems_[index]):std::string_view{};
    });
    favoriteSystem_.name="favorites";
    favoriteList_.setCollectionMode();
    favoriteList_.setArtworkSystemResolver([this](std::size_t index)->std::string_view {
        return index<favoriteSystems_.size()?std::string_view(favoriteSystems_[index]):std::string_view{};
    });
    library_.setCacheDirectory(LibraryCache::defaultDirectory());
    volumeFeedback_.open(); // Optional; unsupported platforms use the stub.
    refreshSystems(false); // A normal restart must preserve valid disk snapshots.

    hapticFeedback_.setEnabled(settings_.notificationVibration);
    refreshController();
    batteryMonitor_.initialize(SDL_GetTicks());
    running_ = true;
    return true;
}

bool Application::createDisplay()
{
    window_ = SDL_CreateWindow(
        "RetroRun Launcher",
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        960,
        544,
        SDL_WINDOW_SHOWN | SDL_WINDOW_RESIZABLE);

    if (!window_) {
        std::cerr << "SDL_CreateWindow failed: " << SDL_GetError() << std::endl;
        return false;
    }

    renderer_ = SDL_CreateRenderer(
        window_,
        -1,
        SDL_RENDERER_ACCELERATED |
        SDL_RENDERER_PRESENTVSYNC);

    if (!renderer_) {
        std::cerr << "SDL_CreateRenderer failed: " << SDL_GetError() << std::endl;
        return false;
    }

    int width = 0, height = 0;
    SDL_GetRendererOutputSize(renderer_, &width, &height);
    configureUiViewport(renderer_);
    std::cout << "Display ready: " << SDL_GetCurrentVideoDriver()
              << " " << width << "x" << height << std::endl;
    bootFramebufferCleared_ = false;
    return true;
}

void Application::destroyDisplay()
{
    screenEffectRenderer_.clear();
    gameTransition_.clear();tabTransition_.clear();
    volumeOverlay_.clearTextures();
    shellView_.clearTextures();
    systemList_.clearTextures();
    infoMenu_.clearTextures();
    logMenu_.clearTextures();
    optionsMenu_.clearTextures();
    textEntry_.clearTextures();
    gameList_.clearArtworkCache();
    favoriteList_.clearArtworkCache();
    activityList_.clearArtworkCache();
    freeGamesList_.clearArtworkCache();demoSceneList_.clearArtworkCache();portsList_.clearArtworkCache();
    activityMenu_.clearTextures();
    screenshots_.clearTextures();
    if (renderer_) {
        SDL_DestroyRenderer(renderer_);
        renderer_ = nullptr;
    }
    if (window_) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
}

void Application::run()
{
    if(navigation_.setHiddenTabs(settings_.hiddenTabs)){
        view_=View::Systems;
        enterCurrentTab();
    }
    Uint32 lastUiFrame=SDL_GetTicks()-16;
    while (running_) {
        const bool systemAnimation=navigation_.section()==Navigation::Section::Systems &&
            ((view_==View::Systems && systemList_.isAnimating()) || (view_==View::Games && (gameTransition_.active() || gameList_.coverReflectionMoving() || gameList_.motionActive(SDL_GetTicks()))));
        const bool favoriteAnimation=navigation_.section()==Navigation::Section::Favorites &&
            (favoriteList_.coverReflectionMoving() || favoriteList_.motionActive(SDL_GetTicks()));
        const bool activityAnimation=navigation_.section()==Navigation::Section::Activity &&
            (activityPage_==ActivityPage::Collections?activityMenu_.isAnimating():
             activityGameList() && (activityList_.coverReflectionMoving() || activityList_.motionActive(SDL_GetTicks())));
        const bool freeGamesAnimation=navigation_.section()==Navigation::Section::FreeGames && (freeGamesList_.motionActive(SDL_GetTicks()) || freeGamesList_.coverReflectionMoving());
        const auto frameNow=SDL_GetTicks();
        const bool animating=windowFocused_ && !displaySleeping_ && (TextMotion::due(frameNow) || volumeOverlay_.isAnimating() || shellView_.isToastAnimating() || infoMenu_.isScrolling() || infoMenu_.coverMoving() ||
            (!textEntry_.isOpen() && !infoMenu_.isOpen() && !optionsMenu_.isOpen() && !logMenu_.isOpen() && ((navigation_.section()==Navigation::Section::DemoScene && (demoSceneList_.motionActive(SDL_GetTicks()) || demoSceneList_.coverReflectionMoving())) || (navigation_.section()==Navigation::Section::Ports && (portsList_.motionActive(SDL_GetTicks()) || portsList_.coverReflectionMoving())) || freeGamesAnimation || systemAnimation || ((navigation_.section()==Navigation::Section::Tools || navigation_.section()==Navigation::Section::Extra) && shellView_.isArtworkAnimating()) || favoriteAnimation || activityAnimation || gameTransition_.active() || tabTransition_.active())));
        // Wait for input when static. The timeout also services status and scraper updates.
        processEvents(displaySleeping_ || !windowFocused_?1000:redraw_?0:animating?std::max(0,16-int(frameNow-lastUiFrame)):brightnessModifiers_?150:TextMotion::waitTimeout(frameNow));
        if (!running_) break;
        uiFrameProfiler_.beginUpdate();update();uiFrameProfiler_.endUpdate();
        if (windowFocused_ && !displaySleeping_ && (redraw_ || (animating && SDL_GetTicks()-lastUiFrame>=16))) {
            lastUiFrame=SDL_GetTicks();
            render();
            redraw_ = false;
            // Frame deadlines wait through SDL events, never a blocking sleep.
        }
    }
}

bool Application::controlsReleased() const
{
    int count=0;const auto* keys=SDL_GetKeyboardState(&count);
    for (int i=0;i<count;++i) if (keys[i]) return false;
    if (controller_) for (int i=0;i<SDL_CONTROLLER_BUTTON_MAX;++i)
        if (SDL_GameControllerGetButton(controller_,static_cast<SDL_GameControllerButton>(i))) return false;
    if(controller_ && (SDL_GameControllerGetAxis(controller_,SDL_CONTROLLER_AXIS_TRIGGERLEFT)>16000 ||
        SDL_GameControllerGetAxis(controller_,SDL_CONTROLLER_AXIS_TRIGGERRIGHT)>16000))return false;
    return true;
}

void Application::sleepDisplay()
{
    navigationRepeat_.reset();logMenu_.setPageTriggers(false,false,SDL_GetTicks());optionsMenu_.setPageTriggers(false,false,SDL_GetTicks());
    sleepFadePending_=false;
    backgroundMusic_.stop();musicRequested_=MusicMode::Off;
    diagnosticTone_.stop();
    uiSounds_.suspend();
    SDL_SetRenderDrawColor(renderer_,0,0,0,255);SDL_RenderClear(renderer_);SDL_RenderPresent(renderer_);
    const bool poweredOff=displaySleep_.suspend();
    std::cout<<"Screensaver: "<<(poweredOff?"backlight powered off":"software blanking only")<<std::endl;
    displaySleeping_=true;redraw_=false;
}

void Application::beginDisplaySleep(Uint32 now)
{
    if (!backgroundMusic_.playing() && !uiSounds_.playing()) { sleepDisplay();return; }
    backgroundMusic_.fadeOut(300);uiSounds_.fadeOut(300);
    sleepFadeStarted_=now;sleepFadePending_=true;
}

void Application::cancelDisplaySleep()
{
    if (!sleepFadePending_) return;
    sleepFadePending_=false;backgroundMusic_.cancelFade();uiSounds_.cancelFade();
}

void Application::wakeDisplay()
{
    uiSounds_.resume();
    if (!displaySleep_.resume()) std::cerr<<"Cannot fully restore backlight settings\n";
    displaySleeping_=false;wakeGuard_=true;woke_=SDL_GetTicks();idle_.reset(woke_);redraw_=true;
}

void Application::refreshController()
{
    if (controller_ && SDL_GameControllerGetAttached(controller_)) return;
    hapticFeedback_.shutdown();
    if (controller_) SDL_GameControllerClose(controller_);
    controller_=nullptr;
    navigationRepeat_.reset();
    brightnessModifiers_=0;
    for (int i=0;i<SDL_NumJoysticks();++i) {
        if (SDL_IsGameController(i) && (controller_=SDL_GameControllerOpen(i))) break;
    }
    if (controller_) hapticFeedback_.initialize(controller_);
}

void Application::processEvents(int timeoutMs)
{
    SDL_Event event;
    bool available = waitLauncherEvent(&event, timeoutMs, displaySleeping_);
    while (running_ && available) {
        if(event.type==SDL_CONTROLLERDEVICEADDED || event.type==SDL_CONTROLLERDEVICEREMOVED)
            refreshController();
        if(event.type==SDL_CONTROLLERBUTTONDOWN || event.type==SDL_CONTROLLERBUTTONUP){
            const unsigned bit=event.cbutton.button==SDL_CONTROLLER_BUTTON_RIGHTSTICK?1:event.cbutton.button==SDL_CONTROLLER_BUTTON_GUIDE?2:event.cbutton.button==SDL_CONTROLLER_BUTTON_LEFTSTICK && wheelVolumeDevice()?4:0;
            if(event.type==SDL_CONTROLLERBUTTONDOWN){if(bit && !brightnessModifiers_)brightnessFeedback_=-1;brightnessModifiers_|=bit;}else brightnessModifiers_&=~bit;
        }
        if(brightnessModifiers_ && event.type==SDL_KEYDOWN && (event.key.keysym.sym==SDLK_VOLUMEUP || event.key.keysym.sym==SDLK_VOLUMEDOWN))brightnessFeedback_=-1;
        if(event.type==SDL_WINDOWEVENT && event.window.event==SDL_WINDOWEVENT_FOCUS_LOST)brightnessModifiers_=0;
        const bool logTrigger=event.type==SDL_CONTROLLERAXISMOTION && (logMenu_.isViewer() || optionsMenu_.isTextViewer()) && controller_ &&
            event.caxis.which==SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller_)) &&
            (event.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERLEFT || event.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT);
        const bool screenshotTrigger=event.type==SDL_CONTROLLERAXISMOTION && controller_ &&
            event.caxis.which==SDL_JoystickInstanceID(SDL_GameControllerGetJoystick(controller_)) &&
            event.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT && navigation_.section()==Navigation::Section::Activity &&
            activityPage_==ActivityPage::Screenshots && screenshots_.expanded() &&
            !optionsMenu_.isOpen() && !infoMenu_.isOpen() && !logMenu_.isOpen() && !textEntry_.isOpen();
        const bool input=(event.type==SDL_KEYDOWN && !event.key.repeat) || event.type==SDL_CONTROLLERBUTTONDOWN ||
            event.type==SDL_MOUSEBUTTONDOWN || ((logTrigger || screenshotTrigger) && event.caxis.value>16000);
        if (input) {
            SelectionLight::interact(SDL_GetTicks());
            cancelDisplaySleep();
            idle_.reset(SDL_GetTicks());
            if (displaySleeping_) { wakeDisplay();available=SDL_PollEvent(&event);continue; }
            if (wakeGuard_) { available=SDL_PollEvent(&event);continue; }
        }
        if (event.type == SDL_QUIT) {
            if(!sd2Formatting_)running_ = false;
        } else if(event.type==SDL_TEXTINPUT && textEntry_.isOpen()){
            if(textEntry_.text(event.text.text)){idle_.reset(SDL_GetTicks());redraw_=true;}
        } else if (event.type == SDL_KEYDOWN && !event.key.repeat) {
            handleKey(event.key.keysym.sym);
            syncBackgroundMusic();
            persistSelection();
            redraw_ = true;
        } else if (event.type == SDL_CONTROLLERBUTTONDOWN) {
            handleControllerButton(event.cbutton.button);
            syncBackgroundMusic();
            persistSelection();
            redraw_ = true;
        } else if(screenshotTrigger && !displaySleeping_ && !wakeGuard_){
            const bool down=event.caxis.value>16000;
            if(down && !screenshotZoomTriggerDown_){screenshots_.zoom(-1);redraw_=true;}
            screenshotZoomTriggerDown_=down;
        } else if (logTrigger && !displaySleeping_ && !wakeGuard_) {
            const bool up=(event.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERLEFT?event.caxis.value:SDL_GameControllerGetAxis(controller_,SDL_CONTROLLER_AXIS_TRIGGERLEFT))>16000;
            const bool down=(event.caxis.axis==SDL_CONTROLLER_AXIS_TRIGGERRIGHT?event.caxis.value:SDL_GameControllerGetAxis(controller_,SDL_CONTROLLER_AXIS_TRIGGERRIGHT))>16000;
            if(logMenu_.isViewer())logMenu_.setPageTriggers(up,down,SDL_GetTicks());
            else optionsMenu_.setPageTriggers(up,down,SDL_GetTicks());
            redraw_=true;
        } else if (event.type == SDL_WINDOWEVENT) {
            if(event.window.event==SDL_WINDOWEVENT_FOCUS_LOST || event.window.event==SDL_WINDOWEVENT_MINIMIZED){windowFocused_=false;cancelUiMotion();}
            else if(event.window.event==SDL_WINDOWEVENT_FOCUS_GAINED || event.window.event==SDL_WINDOWEVENT_RESTORED){windowFocused_=true;cancelUiMotion();}
            redraw_ = true;
        } else if (event.type == SDL_RENDER_DEVICE_RESET) {
            screenEffectRenderer_.clear();
            gameTransition_.clear();tabTransition_.clear();
            volumeOverlay_.clearTextures();
            infoMenu_.clearTextures();
            logMenu_.clearTextures();
            textEntry_.clearTextures();
            shellView_.clearTextures();
            systemList_.clearTextures();
            optionsMenu_.clearTextures();
            gameList_.clearArtworkCache();
            favoriteList_.clearArtworkCache();
            activityList_.clearArtworkCache();
            freeGamesList_.clearArtworkCache();demoSceneList_.clearArtworkCache();portsList_.clearArtworkCache();
            activityMenu_.clearTextures();
            screenshots_.clearTextures();
            redraw_ = true;
        }
        available = SDL_PollEvent(&event);
    }
}

void Application::handleKey(SDL_Keycode key)
{
    SelectionLight::interact(SDL_GetTicks());
    if(sd2Formatting_)return;
    if(textEntry_.isOpen()){
        const auto result=textEntry_.key(key);
        if(result!=TextEntry::Result::None){
            const bool navigation=key==SDLK_UP || key==SDLK_DOWN || key==SDLK_LEFT || key==SDLK_RIGHT ||
                key==SDLK_F2 || key==SDLK_F3 || key==SDLK_HOME || key==SDLK_END;
            playUiSound(navigation?UiSounds::Cue::Navigation:UiSounds::Cue::Button);
        }
        handleTextResult(result);
        return;
    }
    if (key!=SDLK_LEFT && key!=SDLK_RIGHT) {gameTransition_.clear();tabTransition_.clear();}
    if (optionsMenu_.page()==OptionsMenu::Page::Stopping) return;
    if (key==SDLK_UP || key==SDLK_DOWN || key==SDLK_LEFT || key==SDLK_RIGHT || key==SDLK_PAGEUP || key==SDLK_PAGEDOWN)
        playUiSound(UiSounds::Cue::Navigation);
    else if (key==SDLK_RETURN || key==SDLK_SPACE || key==SDLK_ESCAPE || key==SDLK_BACKSPACE ||
             key==SDLK_F1 || key==SDLK_F2 || key==SDLK_TAB || key==SDLK_f)
        playUiSound(UiSounds::Cue::Button);
    if (key == SDLK_F2 || key == SDLK_TAB) {
        if (infoMenu_.page()==InfoMenu::Page::QuickInfo) infoMenu_.close();
        else if(!infoMenu_.isOpen() && !optionsMenu_.isOpen() && !logMenu_.isOpen())infoMenu_.openQuickInfo();
        return;
    }
    if (key == SDLK_F1) {
        if(optionsMenu_.page()==OptionsMenu::Page::Options)optionsMenu_.close();
        else if(!infoMenu_.isOpen() && !optionsMenu_.isOpen() && !logMenu_.isOpen())optionsMenu_.openQuick();
        return;
    }
    if (logMenu_.isOpen()) {
        using Action=LogMenu::Action;
        if(key==SDLK_UP)handleLogAction(Action::Up);
        else if(key==SDLK_DOWN)handleLogAction(Action::Down);
        else if(key==SDLK_LEFT)handleLogAction(Action::Left);
        else if(key==SDLK_RIGHT)handleLogAction(Action::Right);
        else if(key==SDLK_PAGEUP)handleLogAction(Action::PageUp);
        else if(key==SDLK_PAGEDOWN)handleLogAction(Action::PageDown);
        else if(key==SDLK_RETURN || key==SDLK_SPACE)handleLogAction(Action::Accept);
        else if(key==SDLK_ESCAPE || key==SDLK_BACKSPACE)handleLogAction(Action::Back);
        return;
    }
    if (infoMenu_.isOpen()) {
        if (key == SDLK_UP) infoMenu_.handle(InfoMenu::Action::Up);
        else if (key == SDLK_DOWN) infoMenu_.handle(InfoMenu::Action::Down);
        else if (key == SDLK_RETURN || key == SDLK_SPACE) infoMenu_.handle(InfoMenu::Action::Accept);
        else if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) infoMenu_.handle(InfoMenu::Action::Back);
        return;
    }
    if (optionsMenu_.isOpen()) {
        if(utility_==Utility::SaveStates && key==SDLK_f){openStateActions();return;}
        if(handleArchiveKey(key))return;
        if(handleMediaKey(key))return;
        if(handleManualKey(key))return;
        if(handleFileKey(key))return;
        if(key==SDLK_f && (utility_==Utility::Achievements || utility_==Utility::AchievementTrophies)){
            if(utility_==Utility::Achievements)loadAchievementGames(true);else loadAchievementTrophies(true);return;
        }
        if(utility_==Utility::Search && key==SDLK_y){openSearch();return;}
        if(utility_==Utility::Search && key==SDLK_f){searchDirty_=true;submitSearch(searchQuery_);return;}
        if (key == SDLK_UP) handleMenuAction(OptionsMenu::Action::Up);
        else if (key == SDLK_DOWN) handleMenuAction(OptionsMenu::Action::Down);
        else if (key == SDLK_LEFT) handleMenuAction(OptionsMenu::Action::Left);
        else if (key == SDLK_RIGHT) handleMenuAction(OptionsMenu::Action::Right);
        else if (key == SDLK_PAGEUP || key == SDLK_PAGEDOWN) {
            int width=0,height=0;getUiViewportSize(renderer_,&width,&height);
            optionsMenu_.pageList(key==SDLK_PAGEUP?-1:1,width,height);
            if(utility_==Utility::AchievementTrophies)selectAchievementPreview();
        }
        else if (key == SDLK_RETURN || key == SDLK_SPACE) handleMenuAction(OptionsMenu::Action::Accept);
        else if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) handleMenuAction(OptionsMenu::Action::Back);
        return;
    }
    if(navigation_.section()==Navigation::Section::Activity && activityPage_==ActivityPage::Screenshots && screenshots_.expanded()){
        if(key==SDLK_PLUS || key==SDLK_EQUALS){screenshots_.zoom(1);return;}
        if(key==SDLK_MINUS){screenshots_.zoom(-1);return;}
        if(key==SDLK_LEFT || key==SDLK_RIGHT || key==SDLK_UP || key==SDLK_DOWN){
            screenshots_.pan(key==SDLK_LEFT?-1:key==SDLK_RIGHT?1:0,key==SDLK_UP?-1:key==SDLK_DOWN?1:0);return;
        }
    }
    if(handlePortsKey(key))return;
    if(handleDemoSceneKey(key))return;
    if(handleFreeGamesKey(key))return;
    if(key==SDLK_y){openSearch();return;}
    if (key==SDLK_LEFT || key==SDLK_RIGHT) {
        switchSection(key==SDLK_LEFT?-1:1);return;
    }
    if (key==SDLK_PAGEUP || key==SDLK_PAGEDOWN) {
        const int direction=key==SDLK_PAGEUP?-1:1;
        int width=0,height=0;getUiViewportSize(renderer_,&width,&height);
        if(navigation_.section()==Navigation::Section::Systems && view_==View::Games)gameList_.page(direction,height);
        else if(navigation_.section()==Navigation::Section::Favorites)favoriteList_.page(direction,height);
        else if(navigation_.section()==Navigation::Section::Activity && activityGameList())activityList_.page(direction,height);
        return;
    }
    if (navigation_.section() != Navigation::Section::Systems) {
        if (key == SDLK_ESCAPE || key == SDLK_BACKSPACE) {
            if(navigation_.section()==Navigation::Section::Activity) {
                if(activityPage_==ActivityPage::Screenshots && screenshots_.expanded())screenshots_.collapse();
                else activityPage_=ActivityPage::Collections;
                enterActivity();
            }else navigation_.back();
        }
        else if (navigation_.section()==Navigation::Section::Favorites) {
            if (key==SDLK_UP) favoriteList_.previous();
            else if (key==SDLK_DOWN) favoriteList_.next();
            else if (key==SDLK_RETURN || key==SDLK_SPACE) selectFavorite();
            else if (key==SDLK_f) openContextMenu();
        }
        else if (navigation_.section()==Navigation::Section::Activity) {
            if(activityPage_==ActivityPage::Collections) {
                if(key==SDLK_UP)activityMenu_.previous();
                else if(key==SDLK_DOWN)activityMenu_.next();
                else if(key==SDLK_RETURN || key==SDLK_SPACE) {
                    if(activityMenu_.selectedSystem() && activityMenu_.selectedSystem()->name=="auto-retroachievements"){
                        openAchievements(false);return;
                    }
                    activityPage_=activityMenu_.selectedSystem() && activityMenu_.selectedSystem()->name=="imageviewer"?ActivityPage::Screenshots:
                        ActivityPage::Recent;
                    enterActivity();
                }
            }else if(activityPage_==ActivityPage::Screenshots) {
                if(key==SDLK_UP)screenshots_.previous();
                else if(key==SDLK_DOWN)screenshots_.next();
                else if(key==SDLK_RETURN || key==SDLK_SPACE)screenshots_.toggleExpanded();
                else if(key==SDLK_f)openActivityActions();
            }else {
                if(key==SDLK_UP)activityList_.previous();
                else if(key==SDLK_DOWN)activityList_.next();
                else if(key==SDLK_RETURN || key==SDLK_SPACE)selectActivity();
                else if(key==SDLK_f)openActivityActions();
            }
        }
        else if (navigation_.section() == Navigation::Section::Tools || navigation_.section()==Navigation::Section::Extra) {
            if (key == SDLK_UP) shellView_.previousTool();
            else if (key == SDLK_DOWN) shellView_.nextTool();
            else if (key == SDLK_RETURN || key == SDLK_SPACE) {
                if (shellView_.selectedTool() == 0) openLauncherSettings();
                else if (shellView_.selectedTool()==13) openFirmwareUpdates();
                else if (shellView_.selectedTool()==9) infoMenu_.open();
                else if(shellView_.selectedTool()==4)openScripts();
                else if(shellView_.selectedTool()==1)openFileManager();
                else if(shellView_.selectedTool()==6)openDiagnostics();
                else if(shellView_.selectedTool()==5)openBackup();
                else if(shellView_.selectedTool()==2)openArchive();
                else if(shellView_.selectedTool()==3)openMedia();
                else if(shellView_.selectedTool()==7)openEmulatorTests();
                else if(shellView_.selectedTool()==12){navigation_.select(Navigation::Section::Ports);enterPorts();}
                else if(shellView_.selectedTool()==11){navigation_.select(Navigation::Section::DemoScene);enterDemoScene();}
                else if(shellView_.selectedTool()==10){navigation_.select(Navigation::Section::FreeGames);enterFreeGames();}
                else {
                    std::filesystem::path shared;
                    try{shared=sharedRuntimeConfiguration(systems_,configDirectory_);}catch(const std::exception&){}
                    logMenu_.open(shared,configDirectory_/"test-suite/emulator-tests.log");
                }
            }
        }
        return;
    }
    if (key==SDLK_f) { openContextMenu(); return; }
    if (view_ == View::Systems) {
        if (key == SDLK_UP) {
            navigateSystem(-1);
        } else if (key == SDLK_DOWN) {
            navigateSystem(1);
        } else if (
            key == SDLK_RETURN ||
            key == SDLK_SPACE) {
            selectSystem();
        }else if(key==SDLK_ESCAPE||key==SDLK_BACKSPACE)goBack();
    } else {
        if (key == SDLK_UP) {
            gameList_.previous();
        } else if (key == SDLK_DOWN) {
            gameList_.next();
        } else if (
            key == SDLK_RETURN ||
            key == SDLK_SPACE) {
            selectGame();
        } else if (
            key == SDLK_ESCAPE ||
            key == SDLK_BACKSPACE) {
            goBack();
        }
    }
}

void Application::handleControllerButton(Uint8 button)
{
    if (settings_.swapMenuAB) {
        if (button==SDL_CONTROLLER_BUTTON_A) button=SDL_CONTROLLER_BUTTON_B;
        else if (button==SDL_CONTROLLER_BUTTON_B) button=SDL_CONTROLLER_BUTTON_A;
    }
    if((brightnessModifiers_&4) && (button==SDL_CONTROLLER_BUTTON_LEFTSHOULDER || button==SDL_CONTROLLER_BUTTON_RIGHTSHOULDER)){brightnessFeedback_=-1;return;}
    if(utility_==Utility::ControllerTest && optionsMenu_.isOpen() && button==SDL_CONTROLLER_BUTTON_B)return;
    if(textEntry_.isOpen()){
        switch(button){
        case SDL_CONTROLLER_BUTTON_DPAD_UP:handleKey(SDLK_UP);break;
        case SDL_CONTROLLER_BUTTON_DPAD_DOWN:handleKey(SDLK_DOWN);break;
        case SDL_CONTROLLER_BUTTON_DPAD_LEFT:handleKey(SDLK_LEFT);break;
        case SDL_CONTROLLER_BUTTON_DPAD_RIGHT:handleKey(SDLK_RIGHT);break;
        case SDL_CONTROLLER_BUTTON_A:textEntry_.beginDeleteRepeat(true,SDL_GetTicks());handleKey(SDLK_RETURN);break;
        case SDL_CONTROLLER_BUTTON_B:handleKey(SDLK_ESCAPE);break;
        case SDL_CONTROLLER_BUTTON_X:textEntry_.beginDeleteRepeat(false,SDL_GetTicks());handleKey(SDLK_BACKSPACE);break;
        case SDL_CONTROLLER_BUTTON_Y:handleKey(SDLK_TAB);break;
        case SDL_CONTROLLER_BUTTON_LEFTSHOULDER:handleKey(SDLK_F2);break;
        case SDL_CONTROLLER_BUTTON_RIGHTSHOULDER:handleKey(SDLK_F3);break;
        default:break;
        }
        return;
    }else if(button==SDL_CONTROLLER_BUTTON_Y){handleKey(SDLK_y);return;}
    if (optionsMenu_.page()!=OptionsMenu::Page::Stopping) {
        if (button==SDL_CONTROLLER_BUTTON_DPAD_UP || button==SDL_CONTROLLER_BUTTON_DPAD_DOWN)
            playUiSound(UiSounds::Cue::Navigation);
        else if (button==SDL_CONTROLLER_BUTTON_A) playUiSound(UiSounds::Cue::Button);
    }
    if (button == SDL_CONTROLLER_BUTTON_DPAD_LEFT) { handleKey(SDLK_LEFT); return; }
    if (button == SDL_CONTROLLER_BUTTON_DPAD_RIGHT) { handleKey(SDLK_RIGHT); return; }
    screenEffectRenderer_.clear();
    gameTransition_.clear();tabTransition_.clear();
    if (button == SDL_CONTROLLER_BUTTON_X) { if(handleMediaKey(SDLK_x))return;handleKey(SDLK_f); return; }
    if (button == SDL_CONTROLLER_BUTTON_BACK) { handleKey(SDLK_F2); return; }
    if (button == SDL_CONTROLLER_BUTTON_START) {
        handleKey(SDLK_F1);
        return;
    }
    if (button == SDL_CONTROLLER_BUTTON_B) { handleKey(SDLK_ESCAPE); return; }
    if(button==SDL_CONTROLLER_BUTTON_RIGHTSHOULDER && navigation_.section()==Navigation::Section::Activity &&
       activityPage_==ActivityPage::Screenshots && screenshots_.expanded() && !optionsMenu_.isOpen() && !infoMenu_.isOpen() && !logMenu_.isOpen()){
        handleKey(SDLK_PLUS);return;
    }
    if (button == SDL_CONTROLLER_BUTTON_LEFTSHOULDER) { handleKey(SDLK_PAGEUP); return; }
    if (button == SDL_CONTROLLER_BUTTON_RIGHTSHOULDER) { handleKey(SDLK_PAGEDOWN); return; }
    if (logMenu_.isOpen()) {
        if(button==SDL_CONTROLLER_BUTTON_DPAD_UP)handleLogAction(LogMenu::Action::Up);
        else if(button==SDL_CONTROLLER_BUTTON_DPAD_DOWN)handleLogAction(LogMenu::Action::Down);
        else if(button==SDL_CONTROLLER_BUTTON_A)handleLogAction(LogMenu::Action::Accept);
        return;
    }
    if (navigation_.section() != Navigation::Section::Systems && !infoMenu_.isOpen() && !optionsMenu_.isOpen()) {
        if (button == SDL_CONTROLLER_BUTTON_DPAD_UP) handleKey(SDLK_UP);
        else if (button == SDL_CONTROLLER_BUTTON_DPAD_DOWN) handleKey(SDLK_DOWN);
        else if (button == SDL_CONTROLLER_BUTTON_A) handleKey(SDLK_RETURN);
        return;
    }
    if (infoMenu_.isOpen()) {
        if (button == SDL_CONTROLLER_BUTTON_DPAD_UP) infoMenu_.handle(InfoMenu::Action::Up);
        else if (button == SDL_CONTROLLER_BUTTON_DPAD_DOWN) infoMenu_.handle(InfoMenu::Action::Down);
        else if (button == SDL_CONTROLLER_BUTTON_A) infoMenu_.handle(InfoMenu::Action::Accept);
        return;
    }
    if (optionsMenu_.isOpen()) {
        if(button==SDL_CONTROLLER_BUTTON_X && handleFileKey(SDLK_x))return;
        if(button==SDL_CONTROLLER_BUTTON_Y && handleFileKey(SDLK_y))return;
        if (button == SDL_CONTROLLER_BUTTON_DPAD_UP) handleMenuAction(OptionsMenu::Action::Up);
        else if (button == SDL_CONTROLLER_BUTTON_DPAD_DOWN) handleMenuAction(OptionsMenu::Action::Down);
        else if (button == SDL_CONTROLLER_BUTTON_A) handleMenuAction(OptionsMenu::Action::Accept);
        return;
    }
    if (view_ == View::Systems) {
        if (button == SDL_CONTROLLER_BUTTON_DPAD_UP) {
            navigateSystem(-1);
        } else if (button == SDL_CONTROLLER_BUTTON_DPAD_DOWN) {
            navigateSystem(1);
        } else if (button ==
                   SDL_CONTROLLER_BUTTON_A) {
            selectSystem();
        }
    } else {
        if (button ==
            SDL_CONTROLLER_BUTTON_DPAD_UP) {
            gameList_.previous();
        } else if (button ==
                   SDL_CONTROLLER_BUTTON_DPAD_DOWN) {
            gameList_.next();
        } else if (button ==
                   SDL_CONTROLLER_BUTTON_A) {
            selectGame();
        }
    }
}

void Application::handleLogAction(LogMenu::Action action)
{
    const auto result=logMenu_.handle(action);
    if(result==LogMenu::Result::Saved)notify("Settings saved");
    else if(result==LogMenu::Result::Failed)notify("Could not save RetroRun settings",true);
}

void Application::handleMenuAction(OptionsMenu::Action action)
{
    // Network cancellation must remain available while connecting or displaying an error.
    if(action==OptionsMenu::Action::Back && (utility_==Utility::Network || utility_==Utility::NetworkDetail)){
        serviceJob_.stop();serviceOperation_.clear();
        if(utility_==Utility::NetworkDetail)showNetwork();
        else{utility_=Utility::None;optionsMenu_.openSettings(settings_.language,8);}
        redraw_=true;return;
    }

    if(arcadeCheckJob_.running()){
        if(action==OptionsMenu::Action::Back){arcadeCheckJob_.stop();pendingArcadeLaunch_.reset();optionsMenu_.close();redraw_=true;}
        return;
    }
    if(utility_==Utility::SaveStates){
        if(action==OptionsMenu::Action::Left)action=OptionsMenu::Action::Up;
        else if(action==OptionsMenu::Action::Right)action=OptionsMenu::Action::Down;
    }
    if(utility_==Utility::FileBusy){if(action==OptionsMenu::Action::Back && serviceOperation_=="files-extract"){serviceJob_.stop();fileTasks_.clear();showStorageFolder();}return;}
    if(utility_==Utility::FileImage || (utility_==Utility::Archive && archivePage_==ArchivePage::Image) || utility_==Utility::ManualDocument){
        if(action==OptionsMenu::Action::Back){
            if(utility_==Utility::ManualDocument){optionsMenu_.confirmUtility(tr("EXIT MANUAL?"));utility_=Utility::ManualExit;}
            else if(utility_==Utility::Archive){internet_archive::clearPreview(getpid());archivePage_=ArchivePage::Files;showArchive();}
            else{refreshFileRows();optionsMenu_.setUtilitySelection(fileReturnSelection_);}
        }
        else if(action==OptionsMenu::Action::Accept){if(utility_==Utility::ManualDocument)changeManualZoom(1);else optionsMenu_.toggleUtilityImage();}
        else if(!optionsMenu_.utilityImageFits())optionsMenu_.panUtilityImage(action==OptionsMenu::Action::Left?-1:action==OptionsMenu::Action::Right?1:0,action==OptionsMenu::Action::Up?-1:action==OptionsMenu::Action::Down?1:0);
        else if(utility_==Utility::FileImage && (action==OptionsMenu::Action::Left || action==OptionsMenu::Action::Right)){
            const int direction=action==OptionsMenu::Action::Left?-1:1,count=static_cast<int>(storageListing_.entries.size());
            for(int i=fileReturnSelection_+direction;i>=0 && i<count;i+=direction){
                auto ext=storageListing_.entries[i].path.extension().string();std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return std::tolower(c);});
                if(!storageListing_.entries[i].directory && (ext==".png" || ext==".jpg" || ext==".jpeg" || ext==".bmp")){fileReturnSelection_=i;fileSelected_=storageListing_.entries[i].path;showFileContents();break;}
            }
        }
        return;
    }
    const auto request = optionsMenu_.handle(action);
    if(utility_==Utility::ManualExit && handleManualUtility(request))return;
    if(utility_==Utility::SaveStates && request==OptionsMenu::Request::None)updateStatePreview();
    if(utility_==Utility::AchievementTrophies && request==OptionsMenu::Request::None)selectAchievementPreview();
    if (request == OptionsMenu::Request::None) return;
    if(gameStorageReadOnly_&&(request==OptionsMenu::Request::Scrape||request==OptionsMenu::Request::ClearGameMetadata||request==OptionsMenu::Request::ClearSystemMetadata)){
        optionsMenu_.rejectPendingAction();notify("Game card is read-only",true);return;
    }
    if(request==OptionsMenu::Request::OpenSettings){openLauncherSettings();return;}
    if(request==OptionsMenu::Request::OpenTabVisibility){openTabVisibility();return;}
    if(utility_==Utility::TabVisibility){
        if(request==OptionsMenu::Request::UtilityBack){
            utility_=Utility::None;
            optionsMenu_.openSettings(settings_.language,22);
        } else if(request==OptionsMenu::Request::UtilitySelect){
            const int row=optionsMenu_.utilitySelection();
            if(row<0 || static_cast<std::size_t>(row)>=Navigation::tabs.size())return;
            auto candidate=settings_;
            candidate.hiddenTabs^=Navigation::tabBit(row);
            if(candidate.hiddenTabs==Navigation::allTabs){
                notify("Keep at least one tab visible",true);
                return;
            }
            try{
                candidate.save(configDirectory_/"launcher.xml");
                settings_=std::move(candidate);
                if(navigation_.setHiddenTabs(settings_.hiddenTabs)){
                    view_=View::Systems;
                    enterCurrentTab(false);
                }
                openTabVisibility(row);
            } catch(const std::exception& error){notify(error.what(),true);}
        }
        return;
    }
    if(request==OptionsMenu::Request::OpenBiosSource){openBiosSource();return;}
    if(request==OptionsMenu::Request::OpenManuals){openManualSettings();return;}
    if(request==OptionsMenu::Request::ShowManual){openManual();return;}
    if(request==OptionsMenu::Request::OpenCoreUpdates){openCoreUpdates();return;}
    if(request==OptionsMenu::Request::OpenControls){openControls();return;}
    if(request==OptionsMenu::Request::OpenFontSize){utility_=Utility::FontSizes;optionsMenu_.openUtility(tr("FONT SIZE"),{tr("Normal"),tr("Bigger")});const int active=fontSize_=="bigger"?1:0;optionsMenu_.setUtilityActive(active);optionsMenu_.setUtilitySelection(active);return;}
    if(request==OptionsMenu::Request::OpenScreenEffect){utility_=Utility::ScreenEffects;optionsMenu_.openUtility(tr("SCREEN EFFECT"),{tr("Off"),tr("Scanlines"),tr("CRT")});const int active=screenEffect_=="scanlines"?1:screenEffect_=="crt"?2:0;optionsMenu_.setUtilitySelection(active);optionsMenu_.setUtilityActive(active);return;}
    if(request==OptionsMenu::Request::OpenFrontendSettings){openFrontendSettings();return;}
    if(request==OptionsMenu::Request::OpenNativeTheme){openNativeThemes();return;}
    if(request==OptionsMenu::Request::ToggleHighContrast){
        try{auto candidate=settings_;candidate.setHighContrast(!candidate.highContrast());candidate.save(configDirectory_/"launcher.xml");settings_=candidate;applyNativeTheme(NativeThemeRepository(defaultThemeDirectory().parent_path(),configDirectory_/"themes").load(settings_.nativeThemeId()));}
        catch(const std::exception& error){notify(error.what(),true);}return;
    }
    if(request==OptionsMenu::Request::OpenClock){openClock();return;}
    if(request==OptionsMenu::Request::OpenAudio){openAudio(true);return;}
    if(request==OptionsMenu::Request::OpenMusicVolume || request==OptionsMenu::Request::OpenEffectsVolume){
        const bool effects=request==OptionsMenu::Request::OpenEffectsVolume;
        utility_=effects?Utility::EffectsVolume:Utility::MusicVolume;
        const int active=(effects?settings_.effectsVolume:settings_.musicVolume)/5;
        std::vector<std::string> rows;
        for(int volume=0;volume<=100;volume+=5)rows.push_back(std::to_string(volume)+"%");
        optionsMenu_.openUtility(tr(effects?"Sound effects volume":"Music volume"),std::move(rows));
        optionsMenu_.setUtilityActive(active);optionsMenu_.setUtilitySelection(active);return;
    }
    if(request==OptionsMenu::Request::OpenThemeTracks){openThemeTracks();return;}
    if(request==OptionsMenu::Request::ToggleBackgroundMusic ||
       request==OptionsMenu::Request::ToggleMusicPriority){
        auto candidate=settings_;
        if(request==OptionsMenu::Request::ToggleBackgroundMusic)candidate.backgroundMusic=!candidate.backgroundMusic;
        if(request==OptionsMenu::Request::ToggleMusicPriority)candidate.preferUserMusic=!candidate.preferUserMusic;
        applyMusicSettings(candidate);return;
    }
    if(request==OptionsMenu::Request::ToggleDeviceAudio){if(audioVolume_<0){notify("Audio volume control unavailable",true);return;}audioFromSettings_=true;audioSelection_=0;requestAudio("volume-enable");return;}
    if(request==OptionsMenu::Request::OpenDeviceVolume){if(audioVolume_<0){notify("Audio volume control unavailable",true);return;}audioFromSettings_=true;audioSelection_=1;openDeviceVolume();return;}
    if(request==OptionsMenu::Request::OpenNetwork){openNetwork();return;}
    if(request==OptionsMenu::Request::ToggleScrapeProvider){
        try {
            auto candidate=settings_;
            candidate.screenScraperCovers=!candidate.screenScraperCovers;
            candidate.save(configDirectory_/"launcher.xml");
            settings_=std::move(candidate);
            optionsMenu_.setScreenScraperCovers(settings_.screenScraperCovers);
        } catch(const std::exception&) {
            notify("Could not save scraper preference",true);
        }
        return;
    }
    if(request==OptionsMenu::Request::FindScrapeTitle){
        if(scrapeJob_.running()){notify("A scrape is already running",true);return;}
        const auto target=contextGame();
        if(!target.first || !target.second)return;
        scrapeTitleSystem_=target.first->name;
        scrapeTitleRom_=target.second->path;
        scrapeTitleQuery_=target.second->name;
        textPurpose_=TextPurpose::ScrapeTitle;
        textEntry_.open(tr("Scrape with another name"),scrapeTitleQuery_);
        return;
    }
    if(utility_==Utility::ScrapeTitleResults){
        if(request==OptionsMenu::Request::UtilityBack){utility_=Utility::None;optionsMenu_.close();return;}
        if(request==OptionsMenu::Request::UtilitySelect){
            const auto row=static_cast<std::size_t>(optionsMenu_.utilitySelection());
            const auto& candidates=scrapeJob_.candidates();
            if(row<candidates.size()){
                const auto title=candidates[row];
                startScrapeTitle(title,true);
            }else{
                textPurpose_=TextPurpose::ScrapeTitle;
                textEntry_.open(tr("Scrape with another name"),scrapeTitleQuery_);
            }
            return;
        }
    }
    if(request==OptionsMenu::Request::ShowCoreSelection){openRetroRunSettings();return;}
    if(request==OptionsMenu::Request::UtilitySelect || request==OptionsMenu::Request::UtilityBack ||
       request==OptionsMenu::Request::ConfirmUtility || request==OptionsMenu::Request::ApplyClock ||
       request==OptionsMenu::Request::OpenAchievementsSettings){
        handleUtilityRequest(request);return;
    }
    if (request==OptionsMenu::Request::ContinueLaunch) {
        if(pendingArcadeLaunch_){
            auto pending=std::move(*pendingArcadeLaunch_);pendingArcadeLaunch_.reset();
            launchGame(pending.system,pending.game,true,pending.resumeSlot,pending.resumeState,&pending.request);return;
        }
        if (pendingFirmwareLaunch_) {
            auto pending=std::move(*pendingFirmwareLaunch_);pendingFirmwareLaunch_.reset();
            launchGame(pending.first,pending.second,true,pendingResumeSlot_,pendingResumeState_);
        }
        return;
    }
    if(request==OptionsMenu::Request::BrightnessDown || request==OptionsMenu::Request::BrightnessUp) {
        try {
            const int current=brightness_.percent();
            const int value=std::clamp(current+(request==OptionsMenu::Request::BrightnessDown?-5:5),5,100);
            optionsMenu_.setBrightness(value==current?current:brightness_.setPercent(value));
        } catch(const std::exception& error) {
            std::cerr<<"Cannot change brightness: "<<error.what()<<'\n';notify("Could not change brightness",true);
        }
        return;
    }
    if(request==OptionsMenu::Request::OpenDateTime){
        try{optionsMenu_.openDateTime(settings_.clock24Hour,settings_.dateFormat,timeService_.zones(),timeService_.timezone());}
        catch(const std::exception& error){std::cerr<<"Cannot open Date & Time: "<<error.what()<<'\n';notify("Timezone is unavailable",true);}
        return;
    }
    if(request==OptionsMenu::Request::CycleDateFormat || request==OptionsMenu::Request::ToggleClockFormat){
        auto candidate=settings_;
        if(request==OptionsMenu::Request::CycleDateFormat)candidate.dateFormat=static_cast<DateFormat>((static_cast<unsigned>(candidate.dateFormat)+1)%dateFormatNames.size());
        else candidate.clock24Hour=!candidate.clock24Hour;
        try{
            candidate.save(configDirectory_/"launcher.xml");settings_=candidate;
            activityList_.languageChanged();
            screenshots_.setClockStyle(settings_.clock24Hour,settings_.dateFormat);
            optionsMenu_.setClockStyle(settings_.clock24Hour,settings_.dateFormat);notify("Settings saved");
        }catch(const std::exception& error){std::cerr<<"Cannot save Date & Time: "<<error.what()<<'\n';notify("Could not save date and time settings",true);}
        return;
    }
    if(request==OptionsMenu::Request::SetTimezone){
        try{
            timeService_.setTimezone(optionsMenu_.selectedTimezone());optionsMenu_.setTimezoneName(timeService_.timezone());
            activityList_.languageChanged();
            screenshots_.setClockStyle(settings_.clock24Hour,settings_.dateFormat);notify("Timezone changed");
        }catch(const std::exception& error){std::cerr<<"Cannot change timezone: "<<error.what()<<'\n';notify("Could not change timezone",true);}
        return;
    }
    if (request==OptionsMenu::Request::ChangeLanguage) {
        auto candidate=settings_;
        candidate.language=optionsMenu_.selectedLanguage();
        const auto previous=Messages::language();
        try {
            if (!Messages::select(candidate.language,localeDirectory_))
                throw std::runtime_error("Language catalog unavailable");
            candidate.save(configDirectory_/"launcher.xml");
            settings_=candidate;
            systemGameCountDirty_=true;
            shellView_.clearTextures();
            optionsMenu_.clearTextures();
            gameList_.languageChanged();
            favoriteList_.languageChanged();demoSceneList_.languageChanged();
            activityList_.languageChanged();
            optionsMenu_.close();
            notify("Language changed");
        } catch (const std::exception& error) {
            Messages::select(previous,localeDirectory_);
            std::cerr << "Cannot change launcher language: " << error.what() << std::endl;
            optionsMenu_.failed();
        }
        return;
    }
    if(request==OptionsMenu::Request::ToggleMenuAB) {
        auto candidate=settings_;
        candidate.swapMenuAB=!candidate.swapMenuAB;
        try {
            candidate.save(configDirectory_/"launcher.xml");
            settings_=std::move(candidate);
            optionsMenu_.setSwapMenuAB(settings_.swapMenuAB);
            shellView_.setSwapMenuAB(settings_.swapMenuAB);
            redraw_=true;
        } catch(const std::exception& error) { notify(error.what(),true); }
        return;
    }
    if(request==OptionsMenu::Request::ToggleNavigationHints || request==OptionsMenu::Request::ToggleBackgroundGradient){
        auto candidate=settings_;
        if(request==OptionsMenu::Request::ToggleBackgroundGradient)candidate.backgroundGradient=!candidate.backgroundGradient;
        else candidate.navigationHints=!candidate.navigationHints;
        try{
            candidate.save(configDirectory_/"launcher.xml");
            settings_=std::move(candidate);
            applyNavigationHints();
            redraw_=true;
        }catch(const std::exception& error){notify(error.what(),true);}
        return;
    }
    if (request == OptionsMenu::Request::ToggleUiAnimations || request == OptionsMenu::Request::ToggleAnimations || request==OptionsMenu::Request::ToggleMetadata || request==OptionsMenu::Request::ToggleSystemNames || request==OptionsMenu::Request::ToggleCoverStyle ||
        request==OptionsMenu::Request::SetTransition || request==OptionsMenu::Request::SetDisplaySleep || request==OptionsMenu::Request::ToggleUiSounds || request==OptionsMenu::Request::ToggleVibration) {
        auto candidate=settings_;
        if (request==OptionsMenu::Request::ToggleAnimations){
            candidate.animationLevel=static_cast<AnimationLevel>((static_cast<unsigned>(candidate.animationLevel)+1)%3);
            candidate.systemAnimations=candidate.animationLevel!=AnimationLevel::Off;candidate.uiAnimations=candidate.animationLevel==AnimationLevel::Full;
        }
        else if (request==OptionsMenu::Request::ToggleUiAnimations) candidate.uiAnimations=!candidate.uiAnimations;
        else if (request==OptionsMenu::Request::ToggleMetadata) candidate.showMetadata=!candidate.showMetadata;
        else if(request==OptionsMenu::Request::ToggleSystemNames)candidate.systemNames=!candidate.systemNames;
        else if (request==OptionsMenu::Request::ToggleCoverStyle) candidate.coverStyle=candidate.coverStyle==CoverStyle::Flat?CoverStyle::Case:CoverStyle::Flat;
        else if (request==OptionsMenu::Request::SetTransition) candidate.systemTransition=optionsMenu_.selectedTransition();
        else if (request==OptionsMenu::Request::ToggleUiSounds) candidate.uiSounds=!candidate.uiSounds;
        else if (request==OptionsMenu::Request::ToggleVibration) candidate.notificationVibration=!candidate.notificationVibration;
        else candidate.sleepMinutes=optionsMenu_.selectedSleepMinutes();
        try {
            candidate.save(configDirectory_/"launcher.xml");
            settings_=candidate;
            applyAnimationSettings();
            optionsMenu_.setMetadataVisible(settings_.showMetadata);
    optionsMenu_.setSystemNames(settings_.systemNames);systemList_.setSystemNames(settings_.systemNames);
            optionsMenu_.setCoverStyle(settings_.coverStyle);
            infoMenu_.setCoverStyle(settings_.coverStyle);
            optionsMenu_.setTransition(settings_.systemTransition);
            optionsMenu_.setSleepMinutes(settings_.sleepMinutes);
            optionsMenu_.setUiSoundsEnabled(settings_.uiSounds);
            optionsMenu_.setVibrationEnabled(settings_.notificationVibration);
            hapticFeedback_.setEnabled(settings_.notificationVibration);
            if (!uiSounds_.setEnabled(settings_.uiSounds,!backgroundMusic_.playing())) std::cerr<<"UI sounds unavailable: "<<SDL_GetError()<<'\n';
            if (!settings_.uiSounds) backgroundMusic_.clearCue();
            if (request==OptionsMenu::Request::ToggleUiSounds && settings_.uiSounds) playUiSound(UiSounds::Cue::Button);
            syncBackgroundMusic(); // Apply the UI Audio preference after updating cue ownership too.
            systemList_.setTransition(settings_.systemTransition);
            gameList_.setMetadataVisible(settings_.showMetadata);
            gameList_.setCoverStyle(settings_.coverStyle);
            favoriteList_.setMetadataVisible(settings_.showMetadata);
            favoriteList_.setCoverStyle(settings_.coverStyle);
            activityList_.setMetadataVisible(settings_.showMetadata);portsList_.setMetadataVisible(settings_.showMetadata);
            activityList_.setCoverStyle(settings_.coverStyle);
            freeGamesList_.setCoverStyle(settings_.coverStyle);demoSceneList_.setCoverStyle(settings_.coverStyle);portsList_.setCoverStyle(settings_.coverStyle);
            notify("Settings saved");
        } catch (const std::exception& error) {
            std::cerr << "Cannot save launcher settings: " << error.what() << std::endl;
            optionsMenu_.failed();
        }
        return;
    }
    if (request == OptionsMenu::Request::Refresh) { refreshSystems(); persistSelection(); return; }
    if (request == OptionsMenu::Request::ToggleFavorite) { toggleFavorite(); return; }
    if (request==OptionsMenu::Request::ShowSystemFormats) {
        if(const auto* system=systemList_.selectedSystem())
            optionsMenu_.openSystemFormats(system->fullName,system->extensions);
        return;
    }
    if (request==OptionsMenu::Request::ShowMetadata) {
        const auto target=contextGame();
        if(target.first && target.second){
            auto* view=navigation_.section()==Navigation::Section::Activity?&activityList_:navigation_.section()==Navigation::Section::Favorites?&favoriteList_:&gameList_;
            auto file=readGameFileInfo(target.second->path,RomScanner::resolveRomPath(*target.first,configDirectory_));
            if(target.first->retroRun){try{
                const CoreServiceClient service(coreServiceExecutable_,systemsConfigPath_,configDirectory_/"retrorun-profiles.xml");
                const auto saved=service.query("states",target.first->name,target.second->path);
                for(const auto& state:saved.states)if(!state.coreLabel.empty() && std::find(file.savedCores.begin(),file.savedCores.end(),state.coreLabel)==file.savedCores.end())file.savedCores.push_back(state.coreLabel);
            }catch(const std::exception&){file.savedCores.push_back(tr("Unavailable"));}}
            infoMenu_.openGame(*target.second,target.first->fullName,
                favorites_.isFavorite(target.first->name,*target.second),
                [view](SDL_Renderer* renderer){return view->selectedArtwork(renderer);},view->artworkReferenceSize(),
                file);
        }
        return;
    }
    if (request == OptionsMenu::Request::CancelScrape) { scrapeJob_.cancel(); return; }
    const bool clearing=request==OptionsMenu::Request::ClearGameMetadata || request==OptionsMenu::Request::ClearSystemMetadata;
    if (request == OptionsMenu::Request::Scrape || clearing) {
        if (scrapeJob_.running()) { optionsMenu_.showScrape(scrapeJob_.message(),scrapeJob_.clearingMetadata(),scrapeJob_.usesScreenScraper()); return; }
        const auto* selected=systemList_.selectedSystem();
        if(navigation_.section()==Navigation::Section::Favorites || navigation_.section()==Navigation::Section::Activity)
            selected=contextGame().first;
        if (!selected) { optionsMenu_.failed(); return; }
        char* base=SDL_GetBasePath();
        const auto helper=ScrapeJob::resolveExecutable(base ? base : ".");
        SDL_free(base);
        std::string rom;
        if(request==OptionsMenu::Request::ClearGameMetadata || (request==OptionsMenu::Request::Scrape && optionsMenu_.scrapeSingleGame())) {
            const auto target=contextGame();if(!target.first || !target.second){optionsMenu_.failed();return;}
            selected=target.first;rom=target.second->path;
        }
        std::vector<std::string> coverArguments;
        if(!clearing && settings_.screenScraperCovers)coverArguments={"--screenscraper-account",(configDirectory_/"screenscraper-account.xml").string()};
        for(const auto& root:themeAssetContext().roots)if(!root.empty())coverArguments.insert(coverArguments.end(),{"--cover-root",root.string()});
        for(const auto& asset:themeAssetContext().overrides)coverArguments.insert(coverArguments.end(),{"--cover-asset",asset.first+"="+asset.second.string()});
        if(const auto font=activeThemeFont();!font.empty())coverArguments.insert(coverArguments.end(),{"--cover-font",font});
        const bool started=scrapeJob_.start(helper,systemsConfigPath_,selected->name,optionsMenu_.overwriteScraped(),rom,clearing,coverArguments);
        optionsMenu_.showScrape(scrapeJob_.message(),clearing,!clearing && settings_.screenScraperCovers);
        if (!started) optionsMenu_.updateScrape(scrapeJob_.message(),false);
        notify(started?(clearing?"Clearing metadata":"Scrape started"):(clearing?"Could not clear metadata":"Could not start scraper"),!started);
        return;
    }
    // An unhandled/new UI request must never default to a device power action.
    if(request!=OptionsMenu::Request::RestartLauncher && request!=OptionsMenu::Request::Reboot && request!=OptionsMenu::Request::PowerOff){
        std::cerr<<"Unhandled menu request ignored: "<<static_cast<int>(request)<<'\n';return;
    }
    persistSelection();
    render();
    if (request == OptionsMenu::Request::RestartLauncher) {
        if (!session_) { optionsMenu_.failed(); return; }
        const auto selected=currentSelection();
        pendingSession_ = session_->prepareRestart(selected.system,selected.rom,selected.section);
        running_ = false; // Destroy SDL resources before exec, as for a game session.
        return;
    }
    const LaunchResult result = request == OptionsMenu::Request::Reboot
        ? requestSystemReboot() : requestSystemPowerOff();
    if (!result.succeeded()) {
        std::cerr << "System action failed: " << result.error
                  << " (exit " << result.exitCode << ")" << std::endl;
        optionsMenu_.failed();
    }
    // Keep the UI alive until systemd stops it; exiting would trigger Restart=always.
}

void Application::refreshSystems(bool invalidateCache)
{
    if(invalidateCache)vintage::worker().invalidate();
    if(invalidateCache)searchDirty_=true;
    screenEffectRenderer_.clear();
    gameTransition_.clear();tabTransition_.clear();
    favoritesDirty_=true;
    activityDirty_=true;
    systemGameCounts_.clear(); systemGameCountDirty_=true;
    rememberGameSelection();
    const auto* selected = systemList_.selectedSystem();
    const std::string system = selected ? selected->name : "";
    const auto* game = view_ == View::Games ? gameList_.selectedGame() : nullptr;
    const std::string rom = game ? game->path : "";
    gameList_.setContent(nullptr, {});
    library_.clear(invalidateCache);
    refreshGameStorages();
    systems_ = configuredSystems_;
    systems_.erase(std::remove_if(systems_.begin(),systems_.end(),[&](const System& item) {
        return !RomScanner::hasGames(item,configDirectory_);
    }),systems_.end());
    sortSystemsByDisplayName(systems_);
    systemList_.setSystems(&systems_);
    if(!storageChosen_)showStoragePicker();
    systemList_.setEmptyHelp(configuredSystems_.empty()?std::string{}:
        RomScanner::resolveRomPath(configuredSystems_.front(),configDirectory_).string());
    view_ = View::Systems;
    if (!system.empty() && systemList_.selectSystem(system) && !rom.empty()) {
        selectSystem(); gameList_.selectGame(rom);
    }
    std::cout << "Visible systems: " << systems_.size() << "/" << configuredSystems_.size() << std::endl;
    if (navigation_.section()==Navigation::Section::Favorites) loadFavorites();
    if (navigation_.section()==Navigation::Section::Activity && activityGameList()) loadActivity();
}

void Application::updateSystemGameCount()
{
    systemGameCountDirty_=false;
    if(storagePicker_){systemList_.setGameCount(std::nullopt);systemGameCountDirty_=false;return;}
    const auto* system=systemList_.selectedSystem();
    if (!system) return;
    try {
        auto found=systemGameCounts_.find(system->name);
        if (found==systemGameCounts_.end()) {
            const auto count=RomScanner::countGames(*system,configDirectory_);
            found=systemGameCounts_.emplace(system->name,count).first;
        }
        systemList_.setGameCount(found->second);
    } catch (const std::exception& error) {
        std::cerr << "Cannot count games: " << error.what() << std::endl;
        systemList_.setGameCount(std::nullopt);
    }
    redraw_=true;
}

void Application::selectSystem()
{
    if(storagePicker_){if(const auto* card=systemList_.selectedSystem())chooseGameStorage(card->name);return;}
    const System* system =
        systemList_.selectedSystem();

    if (!system) return;

    rememberGameSelection();

    const auto started = std::chrono::steady_clock::now();
    auto games = library_.games(*system, configDirectory_);
    const auto elapsed = std::chrono::duration_cast<std::chrono::microseconds>(
        std::chrono::steady_clock::now()-started).count();

    std::cout
        << "[" << system->name << "] Found "
        << games->size() << " games (" << library_.lastLoadSource() << ", "
        << elapsed / 1000.0 << " ms)"
        << std::endl;

    systemGameCounts_[system->name]=games->size();
    systemList_.setGameCount(games->size());
    systemGameCountDirty_=false;
    gameList_.setSharedContent(
        system, std::move(games));

    const auto saved = gameSelections_.find(system->name);
    const auto* current = gameList_.selectedGame();
    if (saved != gameSelections_.end() && (!current || current->path != saved->second))
        gameList_.selectGame(saved->second); // Missing/deleted ROM: keep the first item.

    view_ = View::Games;
}

void Application::rememberGameSelection()
{
    const auto* system = gameList_.system();
    const auto* game = gameList_.selectedGame();
    if (system && game) gameSelections_[system->name] = game->path;
}

void Application::applyAnimationSettings(){
    SelectionLight::configure(settings_.animationLevel,SDL_GetTicks());
    const auto level=settings_.animationLevel;const bool enabled=level!=AnimationLevel::Off;
    const bool decorative=level==AnimationLevel::Full && settings_.uiAnimations;
    for(auto* list:{&gameList_,&favoriteList_,&activityList_,&freeGamesList_,&demoSceneList_,&portsList_}){list->setAnimationLevel(level);list->setAnimationsEnabled(decorative);}
    infoMenu_.setCoverAnimations(decorative);
    systemList_.setAnimationsEnabled(decorative);activityMenu_.setAnimationsEnabled(decorative);shellView_.setArtworkAnimationsEnabled(decorative);
    shellView_.setToastAnimationsEnabled(level==AnimationLevel::Full);volumeOverlay_.setAnimationsEnabled(level==AnimationLevel::Full);optionsMenu_.setAnimationsEnabled(enabled);
    optionsMenu_.setUiAnimationsEnabled(decorative);optionsMenu_.setAnimationLevel(level);
    gameTransition_.setAnimationLevel(level);tabTransition_.setAnimationLevel(level);
}
void Application::cancelUiMotion(){
    navigationRepeat_.reset();const auto now=SDL_GetTicks();logMenu_.setPageTriggers(false,false,now);optionsMenu_.setPageTriggers(false,false,now);
    SelectionLight::reset();
    gameList_.cancelAnimations();favoriteList_.cancelAnimations();activityList_.cancelAnimations();freeGamesList_.cancelAnimations();demoSceneList_.cancelAnimations();portsList_.cancelAnimations();gameTransition_.clear();tabTransition_.clear();TextMotion::beginFrame();
}
void Application::navigateSystem(int direction){
    gameTransition_.clear();
    if(direction<0)systemList_.previous();else systemList_.next();
    systemGameCountDirty_=true;
}

void Application::openLauncherSettings(){
    utility_=Utility::None;
    try{optionsMenu_.setBrightness(brightness_.supported()?brightness_.percent():-1);}
    catch(const std::exception&){optionsMenu_.setBrightness(-1);}
    optionsMenu_.openSettings(settings_.language);
}

void Application::openTabVisibility(int selected){
    std::vector<std::string> rows, values;
    std::vector<bool> active;
    for(std::size_t i=0;i<Navigation::tabs.size();++i){
        rows.emplace_back(tr(Navigation::tabs[i].label));
        const bool visible=!(settings_.hiddenTabs&Navigation::tabBit(i));
        values.emplace_back(tr(visible?"ON":"OFF"));
        active.push_back(visible);
    }
    utility_=Utility::TabVisibility;
    optionsMenu_.openUtility(tr("Visible tabs"),std::move(rows));
    optionsMenu_.setUtilityValues(std::move(values),std::move(active));
    optionsMenu_.setUtilitySelection(selected);
}

void Application::enterCurrentTab(bool chooseStorage){
    shellView_.setExtraMode(navigation_.section()==Navigation::Section::Extra);
    navigationRepeat_.reset();
    if(navigation_.section()==Navigation::Section::Favorites)loadFavorites();
    else if(navigation_.section()==Navigation::Section::Activity)enterActivity();
    else if(navigation_.section()==Navigation::Section::FreeGames)enterFreeGames();
    else if(chooseStorage && navigation_.section()==Navigation::Section::Systems){
        storageChosen_=false;
        showStoragePicker();
    }
}

void Application::switchSection(int direction)
{
    auto next=navigation_;
    if(direction<0)next.previous();else next.next();
    if(next.section()==navigation_.section())return;
    if((serviceOperation_.rfind("freegames-",0)==0 || serviceOperation_.rfind("demoscene-",0)==0) && serviceJob_.running()){serviceJob_.stop();freeGamesBusy_=false;}
    // Leaving a tab resets presentation only; loaded libraries/artwork survive.
    gameTransition_.clear();
    const auto change=[&]{
        switch(navigation_.section()) {
        case Navigation::Section::Systems:
            view_=View::Systems;systemList_.resetSelection();gameList_.selectIndex(0);
            gameSelections_.clear();systemGameCountDirty_=true;break;
        case Navigation::Section::Favorites:favoriteList_.selectIndex(0);break;
        case Navigation::Section::Activity:
            activityPage_=ActivityPage::Collections;activityMenu_.resetSelection();
            activityList_.selectIndex(0);screenshots_.resetSelection();break;
        case Navigation::Section::FreeGames:freeGamesList_.cancelAnimations();break;
        case Navigation::Section::Ports:portsList_.cancelAnimations();break;
        case Navigation::Section::DemoScene:demoSceneList_.cancelAnimations();break;
        case Navigation::Section::Tools:case Navigation::Section::Extra:shellView_.resetSelection();break;
        }
        navigation_=next;
        enterCurrentTab();
    };
    int width=0,height=0;getUiViewportSize(renderer_,&width,&height);
    const bool allowed=settings_.animationLevel!=AnimationLevel::Off && !optionsMenu_.isOpen() && !infoMenu_.isOpen() && !logMenu_.isOpen() && !textEntry_.isOpen();
    tabTransition_.start(renderer_,width,height,allowed?settings_.systemTransition:SystemTransition::None,
                         -direction,change,[&]{renderContent(width,height);},::navigationHeight(activeThemeMetrics()),
                         settings_.backgroundGradient && nativeTheme_.ambient.a);

}

std::pair<const System*,const Game*> Application::contextGame() const {
    if(navigation_.section()==Navigation::Section::DemoScene)return {&demoSceneSystem_,demoSceneList_.selectedGame()};
    const bool activity=navigation_.section()==Navigation::Section::Activity;
    if(activity && !activityGameList())return {nullptr,nullptr};
    if(!activity && navigation_.section()!=Navigation::Section::Favorites)return {gameList_.system(),gameList_.selectedGame()};
    const auto& view=activity?activityList_:favoriteList_;const auto& ids=activity?activitySystems_:favoriteSystems_;
    const auto* game=view.selectedGame();if(!game)return {nullptr,nullptr};
    const auto& id=ids.at(view.selectedIndex());
    const auto found=std::find_if(systems_.begin(),systems_.end(),[&](const System& system){return system.name==id;});
    return {found==systems_.end()?nullptr:&*found,game};
}

void Application::openContextMenu()
{
    optionsMenu_.setScreenScraperCovers(settings_.screenScraperCovers);
    if (navigation_.section()==Navigation::Section::Systems && view_==View::Systems) {
        if(storagePicker_)return;
        if (systemList_.selectedSystem()) optionsMenu_.openContext(true);
        return;
    }
    const auto target=contextGame();const auto* system=target.first;const auto* game=target.second;
    if(!system || !game)return;
    const auto& id=system->name;
    const bool hasMetadata=game->name!=std::filesystem::path(game->path).stem().string() ||
        !game->description.empty() || !game->image.empty() || !game->marquee.empty() ||
        !game->video.empty() || !game->developer.empty() || !game->publisher.empty() ||
        !game->genre.empty() || !game->players.empty() || !game->releaseDate.empty() || game->rating>=0;
    optionsMenu_.openContext(false,favorites_.isFavorite(id,*game),hasMetadata);
}

void Application::playUiSound(UiSounds::Cue cue)
{
    if(diagnosticTone_.active())return;
    if (!settings_.uiSounds || displaySleeping_ || sleepFadePending_ || (audioVolume_>=0 && !audioEnabled_)) return;
    if (backgroundMusic_.playing()) backgroundMusic_.playCue(uiSounds_.clip(cue),settings_.effectsVolume);
    else uiSounds_.play(cue);
}

void Application::applyMusicSettings(const LauncherSettings& candidate)
{
    try{candidate.save(configDirectory_/"launcher.xml");}
    catch(const std::exception& error){notify(error.what(),true);return;}
    const bool musicChanged=settings_.backgroundMusic!=candidate.backgroundMusic ||
                            settings_.musicVolume!=candidate.musicVolume ||
                            settings_.preferUserMusic!=candidate.preferUserMusic ||
                            settings_.themeTracks!=candidate.themeTracks;
    settings_=candidate;
    optionsMenu_.setMusicSettings(settings_.backgroundMusic,settings_.musicVolume,settings_.preferUserMusic);
    optionsMenu_.setEffectsVolume(settings_.effectsVolume);
    uiSounds_.setVolume(settings_.effectsVolume);
    if(!musicChanged)return;
    refreshThemeTrackName();
    backgroundMusic_.stop();musicRequested_=MusicMode::Off;
    syncBackgroundMusic();
    if(!backgroundMusic_.playing() && !displaySleeping_ && !diagnosticTone_.active())uiSounds_.resume();
}

void Application::syncBackgroundMusic()
{
    if(sleepFadePending_)return;
    if(audioVolume_>=0 && !audioEnabled_){
        backgroundMusic_.stop();
        uiSounds_.suspend();
        musicRequested_=MusicMode::Off;
        return;
    }
    auto wanted=MusicMode::Off;
    if(settings_.musicVolume>0 && (audioVolume_<0 || audioEnabled_) &&
       !displaySleeping_ && !diagnosticTone_.active() && !mediaPlaying_){
        if(infoMenu_.page()==InfoMenu::Page::Credits)wanted=MusicMode::Credits;
        else if(settings_.backgroundMusic)wanted=MusicMode::Background;
    }
    if(wanted==musicRequested_){
        if(backgroundMusic_.playing()){backgroundMusic_.update();if(!backgroundMusic_.playing())uiSounds_.resume();}
        return;
    }
    musicRequested_=wanted;
    backgroundMusic_.stop();
    if(wanted==MusicMode::Off){
        if(!diagnosticTone_.active() && !displaySleeping_ && !mediaPlaying_)uiSounds_.resume();
        return;
    }
    uiSounds_.suspend();
    if(wanted==MusicMode::Credits){
        // The bundled module is about 11 dB louder than the default background track.
        constexpr int creditsTrim = 28;
        const int creditsVolume = (settings_.musicVolume * creditsTrim + 50) / 100;
        for(const auto& track:themeAssetCandidates("music/menu.mod",defaultThemeDirectory()/"music/menu.mod")){
            if(backgroundMusic_.start({track},creditsVolume))return;
        }
        uiSounds_.resume();
        return;
    }
    std::vector<std::filesystem::path> tracks;
    if(settings_.preferUserMusic){
        for(const auto& storage:gameStorages_){
            std::error_code error;
            for(std::filesystem::directory_iterator it(storage.root/"bgm",error),end;
                !error && it!=end && tracks.size()<256;it.increment(error)){
                std::error_code fileError;
                if(!it->is_regular_file(fileError))continue;
                auto ext=it->path().extension().string();
                std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char ch){return std::tolower(ch);});
                if(ext==".mp3" || ext==".flac" || ext==".ogg" || ext==".mod" || ext==".xm" || ext==".it" || ext==".s3m")
                    tracks.push_back(it->path());
            }
        }
        std::sort(tracks.begin(),tracks.end());
        tracks.erase(std::unique(tracks.begin(),tracks.end()),tracks.end());
    }
    if(backgroundMusic_.start(std::move(tracks),settings_.musicVolume))return;
    if(!nativeTheme_.tracks.empty() &&
       backgroundMusic_.start({nativeTheme_.tracks[selectedThemeTrack()].path},settings_.musicVolume))return;
    uiSounds_.resume();
}

void Application::notify(std::string_view message,bool error)
{
    const auto now=SDL_GetTicks();
    shellView_.showToast(message,now,error);
    hapticFeedback_.pulse(now);
}

void Application::toggleFavorite()
{
    const bool collection=navigation_.section()==Navigation::Section::Favorites;
    const auto target=contextGame();const auto* game=target.second;const auto* system=target.first;
    if(!game || !system)return;
    const std::string id=system->name;
    try {
        favorites_.toggle(id,*game);
        notify(favorites_.isFavorite(id,*game)?"Added to favorites":"Removed from favorites");
        gameList_.languageChanged(); // Text only; preserve loaded metadata/artwork.
        favoritesDirty_=true;
        activityDirty_=true;
        if (collection) loadFavorites();
        if(navigation_.section()==Navigation::Section::Activity)loadActivity();
    } catch (const std::exception& error) {
        std::cerr << "Cannot save favorite: " << error.what() << std::endl;
        notify("Could not save favorite",true);
    }
}

void Application::loadFavorites()
{
    if (!favoriteViewInitialized_) {
        if (!favoriteList_.initialize()) { favoriteList_.shutdown(); optionsMenu_.failed(); return; }
        favoriteViewInitialized_=true;
    }
    if (!favoritesDirty_) return;
    const auto* previous=favoriteList_.selectedGame();
    const std::string previousPath=previous?previous->path:"";
    const auto index=favoriteList_.selectedIndex();
    const std::string previousSystem=index<favoriteSystems_.size()?favoriteSystems_[index]:"";
    std::vector<Game> games;
    std::vector<std::string> systems;
    try {
        for (auto& entry:collectFavorites(library_,favorites_,systems_,configDirectory_)) {
            const auto system=std::find_if(systems_.begin(),systems_.end(),[&](const System& value){
                return value.name==entry.system;
            });
            entry.game.name+=" · "+(system->fullName.empty()?system->name:system->fullName);
            games.push_back(std::move(entry.game));
            systems.push_back(std::move(entry.system));
        }
    } catch (const std::exception& error) {
        std::cerr << "Cannot load favorites: " << error.what() << std::endl;
        optionsMenu_.failed(); return;
    }
    std::size_t next=index;
    for (std::size_t i=0;i<games.size();++i)
        if (games[i].path==previousPath && systems[i]==previousSystem) { next=i; break; }
    favoriteSystems_=std::move(systems);
    favoriteList_.setContent(&favoriteSystem_,std::move(games));
    favoriteList_.selectIndex(next);
    favoritesDirty_=false;
}

void Application::selectFavorite()
{
    const auto* game=favoriteList_.selectedGame();
    if (!game) return;
    const auto& id=favoriteSystems_.at(favoriteList_.selectedIndex());
    const auto system=std::find_if(systems_.begin(),systems_.end(),[&](const System& value){return value.name==id;});
    if (system!=systems_.end()) launchGame(*system,*game);
}

void Application::enterActivity() {
    if(activityGameList())loadActivity();
    else if(activityPage_==ActivityPage::Screenshots)loadScreenshots();
    else if(!activityMenuInitialized_) {
        activityMenuInitialized_=activityMenu_.initialize();
        if(activityMenuInitialized_){activityMenu_.configureConsoleArtwork(defaultThemeDirectory(),"activity");activityMenu_.useMenuLabels(defaultThemeDirectory());}
        if(!activityMenuInitialized_)notify("Activity unavailable",true);
    }
}
void Application::loadScreenshots(bool refresh) {
    if(!screenshots_.initialize()){notify("Screenshot gallery unavailable",true);return;}
    if(!screenshots_.loaded() || refresh) {
        try{screenshots_.refresh(screenshotDirectories(configuredSystems_,configDirectory_));}
        catch(const std::exception& error){std::cerr<<"Cannot open screenshots: "<<error.what()<<'\n';notify("Screenshot gallery unavailable",true);}
    }
}

void Application::loadActivity() {
    activityList_.setCollectionTitle(tr("LAST PLAYED"));
    if(!activityInitialized_) {
        if(!activityList_.initialize()){activityList_.shutdown();notify("Activity unavailable",true);return;}
        activityList_.setDetailRowsResolver([this](const Game& game){
            GameListView::DetailRows rows{};
            const auto index=activityList_.selectedIndex();
            if(index>=activitySystems_.size())return rows;
            const auto found=std::find_if(activityHistory_.begin(),activityHistory_.end(),[&](const RecentGame& item){
                return item.system==activitySystems_[index] && item.path==game.path;
            });
            if(found==activityHistory_.end())return rows;
            std::string when=tr("Unavailable");
            if(found->launched<=static_cast<std::uint64_t>(std::numeric_limits<std::time_t>::max())){
                const auto stamp=static_cast<std::time_t>(found->launched);std::tm local{};
                if(localtime_r(&stamp,&local))when=displayDate(local,settings_.dateFormat)+" "+displayTime(local,settings_.clock24Hour);
            }
            rows[0]={tr("Last played: "),std::move(when)};
            const auto duration=[](std::uint64_t seconds){
                auto two=[](std::uint64_t value){return (value<10?"0":"")+std::to_string(value);};
                return std::to_string(seconds/3600)+":"+two(seconds/60%60)+":"+two(seconds%60);
            };
            rows[1]={tr("Last session: "),found->lastSessionSeconds?duration(*found->lastSessionSeconds):tr("Unavailable")};
            rows[2]={tr("Sessions: "),std::to_string(found->count)+(found->lastSessionSeconds?" · "+duration(found->totalSessionSeconds):"")};
            return rows;
        });
        activityInitialized_=true;
    }
    if(!activityDirty_ && loadedActivityPage_==activityPage_)return;
    const auto index=activityList_.selectedIndex();const auto* old=activityList_.selectedGame();
    const std::string oldPath=old?old->path:"",oldSystem=index<activitySystems_.size()?activitySystems_[index]:"";
    try {
        std::vector<Game> games;std::vector<std::string> ids;std::size_t selected=index;
        activityHistory_=RecentGames::load(configDirectory_/"activity.xml");
        for(auto& entry:collectRecentGames(activityHistory_,library_,systems_,configDirectory_)) {
            const auto system=std::find_if(systems_.begin(),systems_.end(),[&](const System& value){return value.name==entry.first;});
            if(entry.first==oldSystem && entry.second.path==oldPath)selected=games.size();
            entry.second.favorite=favorites_.isFavorite(entry.first,entry.second);
            entry.second.name+=" · "+(system->fullName.empty()?system->name:system->fullName);
            ids.push_back(entry.first);games.push_back(std::move(entry.second));
        }
        activitySystems_=std::move(ids);activityList_.setContent(&activitySystem_,std::move(games));
        activityList_.selectIndex(selected);activityDirty_=false;loadedActivityPage_=activityPage_;
    }catch(const std::exception& error){std::cerr<<"Cannot load activity: "<<error.what()<<'\n';notify("Activity unavailable",true);}
}
void Application::selectActivity() {
    const auto target=contextGame();if(target.first && target.second)launchGame(*target.first,*target.second);
}

void Application::selectGame()
{
    const Game* game = gameList_.selectedGame();
    const System* system = systemList_.selectedSystem();

    if (!game || !system) return;

    launchGame(*system, *game);
}

void Application::restoreSelection(const std::string& system, const std::string& rom,
                                   const std::string& section)
{
    if(section=="ports"){view_=View::Systems;navigation_.select(Navigation::Section::Ports);portsResume_=rom;enterPorts();return;}
    if(section=="demoscene"){view_=View::Systems;navigation_.select(Navigation::Section::DemoScene);demoSceneResume_=rom;enterDemoScene();return;}
    if(section=="free-games"){systemList_.selectSystem(system);view_=View::Systems;navigation_.select(Navigation::Section::FreeGames);freeGamesRestorePath_=rom;enterFreeGames();return;}
    if(section=="tests"){navigation_.select(Navigation::Section::Tools);shellView_.selectTool(7);utility_=Utility::EmulatorTests;startEmulatorTests("tests-resume");return;}
    if(storagePicker_){storageChosen_=true;storagePicker_=false;systemList_.setSystems(&systems_);}
    if (!systemList_.selectSystem(system)) {
        std::cerr << "Resume system no longer available: " << system << std::endl;
    } else if (!rom.empty()) {
        selectSystem(); // Reload this system only after a full process restart.
        if (!gameList_.selectGame(rom))
            std::cerr << "Resume ROM no longer available: " << rom << std::endl;
    }
    if (section=="favorites") {
        loadFavorites();
        navigation_.select(Navigation::Section::Favorites);
        for (std::size_t i=0;i<favoriteSystems_.size();++i) {
            favoriteList_.selectIndex(i);
            if (favoriteSystems_[i]==system && favoriteList_.selectedGame()->path==rom) break;
            if (i+1==favoriteSystems_.size()) favoriteList_.selectIndex(0);
        }
        std::cout << "Resumed Favorites section" << std::endl;
    }
    if(section=="activity" || section=="continue") {
        activityPage_=ActivityPage::Recent;loadActivity();navigation_.select(Navigation::Section::Activity);
        for(std::size_t i=0;i<activitySystems_.size();++i) {
            activityList_.selectIndex(i);
            if(activitySystems_[i]==system && activityList_.selectedGame()->path==rom)break;
            if(i+1==activitySystems_.size())activityList_.selectIndex(0);
        }
    }
    render();
    const Game* selected = gameList_.selectedGame();
    std::cout << "Resumed system " << system << ", game "
              << (selected ? selected->path : "<none>") << std::endl;
    persistSelection();
}

LauncherSelection Application::currentSelection() const
{
    LauncherSelection selection;
    if(navigation_.section()==Navigation::Section::Ports){selection.section="ports";selection.system="ports";if(const auto* game=portsList_.selectedGame())selection.rom=game->path;return selection;}
    if(navigation_.section()==Navigation::Section::DemoScene){selection.section="demoscene";selection.system="demoscene";if(auto* game=demoSceneList_.selectedGame())selection.rom=game->path;return selection;}
    if(navigation_.section()==Navigation::Section::FreeGames){selection.section="free-games";if(const auto* game=freeGamesList_.selectedGame())for(const auto& item:freeGames_)if(item.id==game->relativePath){selection.system=item.system;selection.rom=item.path;break;}return selection;}
    if (const auto* system=systemList_.selectedSystem()) {
        selection.system=system->name;
        if (view_==View::Games && gameList_.selectedGame()) selection.rom=gameList_.selectedGame()->path;
    }
    if (navigation_.section()==Navigation::Section::Favorites) {
        selection.section="favorites";
        if (const auto* game=favoriteList_.selectedGame()) {
            selection.system=favoriteSystems_.at(favoriteList_.selectedIndex());
            selection.rom=game->path;
        }
    }
    if(navigation_.section()==Navigation::Section::Activity) {
        selection.section="activity";
        if(const auto* game=activityList_.selectedGame()){selection.system=activitySystems_.at(activityList_.selectedIndex());selection.rom=game->path;}
    }
    return selection;
}

void Application::persistSelection()
{
    if (!session_) return;
    const auto selection=currentSelection();
    if (selection.system.empty()) return;
    if (savedSelection_ && savedSelection_->system==selection.system &&
        savedSelection_->rom==selection.rom && savedSelection_->section==selection.section) return;
    try {
        session_->saveSelection(selection);
        savedSelection_ = std::move(selection);
    } catch (const std::exception& error) {
        std::cerr << "Selection checkpoint: " << error.what() << std::endl;
    }
}

bool Application::launchGame(const System& system, const Game& game,bool firmwareAcknowledged,int resumeSlot,const std::string& resumeState,const LaunchRequest* preparedRequest)
{
    cancelUiMotion();
    backgroundMusic_.stop();musicRequested_=MusicMode::Off;
    if (scrapeJob_.running()) scrapeJob_.stop();
    LaunchRequest request;
    try {
        PreparedGame prepared;if(preparedRequest)prepared.request=*preparedRequest;else prepared=prepareGame(system,game,configDirectory_,systemsConfigPath_,coreServiceExecutable_,firmwareAcknowledged,resumeSlot,resumeState);
        if(prepared.stateChoice){openStatePicker(system,game,*prepared.stateChoice);redraw_=true;return false;}
        request=std::move(prepared.request);
        if(!firmwareAcknowledged)pendingFirmwareLaunch_.reset();
        if(prepared.firmware){
            const auto& warning=*prepared.firmware;
            pendingFirmwareLaunch_=std::make_pair(system,game);pendingResumeSlot_=resumeSlot;pendingResumeState_=resumeState;
            const std::string message=std::string(tr(warning.required?"Region-dependent BIOS missing or invalid":"No external BIOS found; HLE fallback may reduce compatibility"))+
                "\n\n"+warning.expected+"\n\n"+tr("Directory")+": "+warning.directory.string()+"\n\n"+tr("Launch anyway?");
            optionsMenu_.openFirmware(message);redraw_=true;return false;
        }
        if(!preparedRequest && startArcadeCheck(system,game,request,resumeSlot,resumeState))return false;
        if (session_) {
            pendingSession_=prepareTrackedSession(*session_,request,{system.name,game.path,currentSelection().section},configDirectory_/"activity.xml");
            SDL_SetRenderDrawColor(renderer_, 0, 0, 0, 255);
            SDL_RenderClear(renderer_);
            SDL_RenderPresent(renderer_);
            running_ = false;
            std::cout << "Releasing launcher process for " << game.name << std::endl;
            return true;
        }
    } catch (const std::exception& exception) {
        std::cerr << "Cannot launch " << game.name << ": "
                  << exception.what() << std::endl;
        utility_=Utility::LaunchError;
        optionsMenu_.openUtilityText(tr("GAME ERROR"),std::string(tr(exception.what()))+"\n\n"+tr("See Tools > Logs for details."));redraw_=true;
        return false;
    }

    std::cout << "Launching: " << game.name << std::endl;
    for (const auto& argument : request.arguments)
        std::cout << "  argv: " << argument << std::endl;

    const char* driver = SDL_GetCurrentVideoDriver();
    uiSounds_.suspend();
    const bool releaseVideo = driver && SDL_strcasecmp(driver, "kmsdrm") == 0;
    if (releaseVideo) {
        // Hiding a KMS window does not release its scanout/DRM state. Keep
        // library data and fonts alive, but release renderer-owned resources.
        destroyDisplay();
        SDL_QuitSubSystem(SDL_INIT_VIDEO);
        std::cout << "KMS display released for game." << std::endl;
    } else {
        SDL_HideWindow(window_);
    }
    const auto activityStarted=static_cast<std::uint64_t>(std::time(nullptr));
    const auto sessionClock=std::chrono::steady_clock::now();
    const LaunchResult result = GameLauncher().launch(request);
    const auto sessionSeconds=static_cast<std::uint64_t>(std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now()-sessionClock).count());
    if (releaseVideo) {
        if (SDL_InitSubSystem(SDL_INIT_VIDEO) != 0 || !createDisplay()) {
            std::cerr << "Cannot restore launcher display: " << SDL_GetError() << std::endl;
            running_ = false;
            return false;
        }
    }
    SDL_ShowWindow(window_);
    uiSounds_.resume();
    SDL_RaiseWindow(window_);
    SDL_PumpEvents();
    // Input buffered while the emulator owned focus must not relaunch a game
    // or navigate away on return. Preserve quit and device events.
    SDL_FlushEvents(SDL_KEYDOWN, SDL_KEYUP);
    SDL_FlushEvents(SDL_CONTROLLERAXISMOTION, SDL_CONTROLLERBUTTONUP);

    if(!result.error.empty() || result.signal || result.exitCode)showGameError(!result.error.empty()?127:result.signal?-result.signal:system.retroRun?result.exitCode:1);
    if (!result.error.empty()) {
        std::cerr << "Launch failed: " << result.error << std::endl;
    } else if (result.signal) {
        std::cerr << "Game terminated by signal " << result.signal << std::endl;
    } else {
        std::cout << "Game exited with status " << result.exitCode << std::endl;
    }
    if(result.error.empty()) {
        try {const auto file=configDirectory_/"activity.xml";
            serviceOperation_="activity-finish";
            serviceJob_.start(libraryServiceExecutable_,{"--operation","record-finish","--activity",file.string(),"--system",system.name,"--rom",game.path,"--launched",std::to_string(activityStarted),"--seconds",std::to_string(sessionSeconds),"--outcome",result.signal?"crash":result.exitCode?"error":"clean"});activityDirty_=true;if(navigation_.section()==Navigation::Section::Activity)loadActivity();}
        catch(const std::exception& error){std::cerr<<"Cannot record activity: "<<error.what()<<'\n';}
    }
    std::cout << "Returned to RetroRun Launcher." << std::endl;
    return result.succeeded();
}

void Application::goBack()
{
    if(view_==View::Systems){storageChosen_=false;showStoragePicker();}
    view_ = View::Systems;
    systemGameCountDirty_=true;
}

void Application::update()
{
    const Uint32 now=SDL_GetTicks();
    if(windowFocused_ && !displaySleeping_ && !optionsMenu_.isOpen() && !infoMenu_.isOpen() && !logMenu_.isOpen() && !textEntry_.isOpen()){
    if(navigation_.section()==Navigation::Section::Favorites)redraw_=favoriteList_.updateArtwork(renderer_,now)||redraw_;
    else if(navigation_.section()==Navigation::Section::Activity && activityPage_==ActivityPage::Recent)redraw_=activityList_.updateArtwork(renderer_,now)||redraw_;
    else if(navigation_.section()==Navigation::Section::DemoScene)redraw_=demoSceneList_.updateArtwork(renderer_,now)||redraw_;
    else if(navigation_.section()==Navigation::Section::Ports)redraw_=portsList_.updateArtwork(renderer_,now)||redraw_;
    else if(navigation_.section()==Navigation::Section::FreeGames)redraw_=freeGamesList_.updateArtwork(renderer_,now)||redraw_;
    else if(navigation_.section()==Navigation::Section::Systems && view_==View::Games)redraw_=gameList_.updateArtwork(renderer_,now)||redraw_;
    }
    updateServiceJob();
    updateArcadeCheck();
    offerForeignStorage();
    updateMediaEpg();
    updateAchievementActivity(now);
    if (optionsMenu_.page()!=OptionsMenu::Page::Firmware) pendingFirmwareLaunch_.reset();
    if (gameTransition_.update(now)) redraw_=true;
    if (tabTransition_.update(now)) redraw_=true;
    uiSounds_.update();
    updateArchiveProgress();
    updateMediaProgress();
    updateFileProgress();
    updateBackupProgress();
    updateEmulatorTestsProgress();
    updateFreeGames(now);
    updateDemoScene();
    if(utility_==Utility::ScriptBusy)idle_.reset(now);
    if (wakeGuard_ && now-woke_>=250 && controlsReleased()) wakeGuard_=false;
    // The hardware daemon owns R3+volume. Observe its result while the modifier
    // is held; never change brightness or volume from this feedback path.
    if(brightnessModifiers_ && !displaySleeping_ && now-brightnessPolled_>=150 && brightness_.supported()){
        brightnessPolled_=now;
        try{const int value=brightness_.percent();if(value!=brightnessFeedback_){brightnessFeedback_=value;volumeOverlay_.showBrightness(value,now);idle_.reset(now);redraw_=true;}}catch(...){}
    }
    bool volumeLimit = false;
    if (const auto volume = volumeFeedback_.takeLatest(&volumeLimit)) {
        cancelDisplaySleep();
        idle_.reset(now);
        if (displaySleeping_) wakeDisplay();
        else volumeOverlay_.show(*volume,now);
        if (volumeLimit) hapticFeedback_.pulse(now);
        if(optionsMenu_.isAudioSettings() || utility_==Utility::AudioSettings){
            audioVolume_=*volume;audioEnabled_=*volume>0;optionsMenu_.setDeviceAudio(audioVolume_,audioEnabled_);
        }
        redraw_ = true;
    }
    const bool artworkVisible=windowFocused_ && !displaySleeping_ && !sleepFadePending_ && !optionsMenu_.isOpen() && !infoMenu_.isOpen() &&
        !logMenu_.isOpen() && !textEntry_.isOpen() && !tabTransition_.active();
    if(gameList_.updateCoverReflection(now,artworkVisible && navigation_.section()==Navigation::Section::Systems && view_==View::Games))redraw_=true;
    if(favoriteList_.updateCoverReflection(now,artworkVisible && navigation_.section()==Navigation::Section::Favorites))redraw_=true;
    if(activityList_.updateCoverReflection(now,artworkVisible && navigation_.section()==Navigation::Section::Activity && activityGameList()))redraw_=true;
    int animationWidth=0,animationHeight=0;getUiViewportSize(renderer_,&animationWidth,&animationHeight);
    gameList_.updatePresentation(renderer_,animationWidth,animationHeight,now,artworkVisible && navigation_.section()==Navigation::Section::Systems && view_==View::Games);
    favoriteList_.updatePresentation(renderer_,animationWidth,animationHeight,now,artworkVisible && navigation_.section()==Navigation::Section::Favorites);
    activityList_.updatePresentation(renderer_,animationWidth,animationHeight,now,artworkVisible && navigation_.section()==Navigation::Section::Activity && activityGameList());
    portsList_.updatePresentation(renderer_,animationWidth,animationHeight,now,artworkVisible && navigation_.section()==Navigation::Section::Ports);
    if(portsList_.updateCoverReflection(now,artworkVisible && navigation_.section()==Navigation::Section::Ports))redraw_=true;
    demoSceneList_.updatePresentation(renderer_,animationWidth,animationHeight,now,artworkVisible && navigation_.section()==Navigation::Section::DemoScene);
    if(demoSceneList_.updateCoverReflection(now,artworkVisible && navigation_.section()==Navigation::Section::DemoScene))redraw_=true;
    freeGamesList_.updatePresentation(renderer_,animationWidth,animationHeight,now,artworkVisible && navigation_.section()==Navigation::Section::FreeGames);
    if(freeGamesList_.updateCoverReflection(now,artworkVisible && navigation_.section()==Navigation::Section::FreeGames))redraw_=true;
    systemList_.updateArtworkAnimation(now,artworkVisible && navigation_.section()==Navigation::Section::Systems && view_==View::Systems);
    activityMenu_.updateArtworkAnimation(now,artworkVisible && navigation_.section()==Navigation::Section::Activity && activityPage_==ActivityPage::Collections);
    shellView_.updateArtworkAnimation(now,artworkVisible && (navigation_.section()==Navigation::Section::Tools || navigation_.section()==Navigation::Section::Extra));
    if(!screenshots_.expanded() || navigation_.section()!=Navigation::Section::Activity || activityPage_!=ActivityPage::Screenshots ||
       optionsMenu_.isOpen() || infoMenu_.isOpen() || logMenu_.isOpen() || textEntry_.isOpen())screenshotZoomTriggerDown_=false;
    if (displaySleeping_) return;
    if(!wakeGuard_ && !sleepFadePending_ && optionsMenu_.page()!=OptionsMenu::Page::Stopping){
        const auto* keys=SDL_GetKeyboardState(nullptr);
        unsigned held=0;
        const auto pressed=[&](SDL_Scancode key,SDL_GameControllerButton button){
            return keys[key] || (controller_ && SDL_GameControllerGetButton(controller_,button));
        };
        if(textEntry_.updateDeleteRepeat(pressed(SDL_SCANCODE_RETURN,SDL_CONTROLLER_BUTTON_A),
            pressed(SDL_SCANCODE_BACKSPACE,SDL_CONTROLLER_BUTTON_X),now)){
            idle_.reset(now);redraw_=true;
        }
        const bool list=!infoMenu_.isOpen() || infoMenu_.page()==InfoMenu::Page::Menu || infoMenu_.page()==InfoMenu::Page::Info ||
            (infoMenu_.page()==InfoMenu::Page::GameInfo && !infoMenu_.expandedArtwork());
        const bool paging=!infoMenu_.isOpen();
        if(list && pressed(SDL_SCANCODE_UP,SDL_CONTROLLER_BUTTON_DPAD_UP))held|=NavigationRepeat::Up;
        if(list && pressed(SDL_SCANCODE_DOWN,SDL_CONTROLLER_BUTTON_DPAD_DOWN))held|=NavigationRepeat::Down;
        const bool screenshotPan=navigation_.section()==Navigation::Section::Activity && activityPage_==ActivityPage::Screenshots &&
            screenshots_.zoomed() && !optionsMenu_.isOpen() && !infoMenu_.isOpen() && !logMenu_.isOpen() && !textEntry_.isOpen();
        const bool imagePan=(optionsMenu_.page()==OptionsMenu::Page::Utility &&
            (utility_==Utility::ManualDocument || utility_==Utility::FileImage || (utility_==Utility::Archive && archivePage_==ArchivePage::Image)) && !optionsMenu_.utilityImageFits()) || screenshotPan;
        if(imagePan && pressed(SDL_SCANCODE_LEFT,SDL_CONTROLLER_BUTTON_DPAD_LEFT))held|=NavigationRepeat::Left;
        if(imagePan && pressed(SDL_SCANCODE_RIGHT,SDL_CONTROLLER_BUTTON_DPAD_RIGHT))held|=NavigationRepeat::Right;
        if(paging && pressed(SDL_SCANCODE_PAGEUP,SDL_CONTROLLER_BUTTON_LEFTSHOULDER))held|=NavigationRepeat::Previous;
        if(paging && pressed(SDL_SCANCODE_PAGEDOWN,SDL_CONTROLLER_BUTTON_RIGHTSHOULDER))held|=NavigationRepeat::Next;
        const auto repeat=navigationRepeat_.update(held,now,optionsMenu_.isTextViewer());
        if(repeat){
            handleKey(repeat==NavigationRepeat::Up?SDLK_UP:repeat==NavigationRepeat::Down?SDLK_DOWN:
                repeat==NavigationRepeat::Left?SDLK_LEFT:repeat==NavigationRepeat::Right?SDLK_RIGHT:
                repeat==NavigationRepeat::Previous?SDLK_PAGEUP:SDLK_PAGEDOWN);
            idle_.reset(now);persistSelection();redraw_=true;
        }
        if(logMenu_.updatePaging(now) || optionsMenu_.updatePaging(now)){idle_.reset(now);redraw_=true;}
    }else {navigationRepeat_.reset();logMenu_.setPageTriggers(false,false,now);optionsMenu_.setPageTriggers(false,false,now);}
    if (sleepFadePending_) {
        if (now-sleepFadeStarted_>=300) sleepDisplay();
        return;
    }
    syncBackgroundMusic();
    updateUtilities(now);
    updateFirmware(now);
    const bool powerVisible=utility_==Utility::PowerDiagnostics && optionsMenu_.page()==OptionsMenu::Page::Utility;
    batteryMonitor_.setDiagnosticsActive(powerVisible,now);
    if (const auto threshold=batteryMonitor_.poll(now)) {
        notify(*threshold==20?"Battery at 20% or below":
               *threshold==10?"Battery at 10% or below":"Battery at 5% or below",true);
        redraw_=true;
    }
    if(powerVisible && powerRevision_!=batteryMonitor_.revision())showPowerDiagnostics();
    if (arcadeCheckJob_.running() || scrapeJob_.running() || utility_==Utility::FileBusy || serviceJob_.running() || optionsMenu_.page()==OptionsMenu::Page::Stopping) idle_.reset(now);
    else if (idle_.due(now,settings_.sleepMinutes)) {
        if (controlsReleased()) { beginDisplaySleep(now);return; }
        idle_.reset(now);
    }
    if(infoMenu_.updateCover(now,windowFocused_ && !textEntry_.isOpen() && !optionsMenu_.isOpen()))redraw_=true;
    if (volumeOverlay_.update(now)) redraw_ = true;
    if (shellView_.updateToast(now)) redraw_=true;
    if (scrapeJob_.running() && now-scrapePolled_ >= 100) {
        scrapePolled_=now;
        if (scrapeJob_.poll()) {
            redraw_ = true;
            optionsMenu_.updateScrape(tr(scrapeJob_.message().c_str()),scrapeJob_.running());
            if (!scrapeJob_.running()) {
                if(scrapeTitleSearching_){
                    scrapeTitleSearching_=false;
                    if(scrapeJob_.succeeded() && optionsMenu_.isOpen()){
                        auto rows=scrapeJob_.candidates();
                        const bool found=!rows.empty();
                        rows.push_back(tr("Scrape with another name"));
                        utility_=Utility::ScrapeTitleResults;
                        optionsMenu_.openUtility(tr(found?"Choose matching game":"No matching games"),std::move(rows));
                    }else if(optionsMenu_.isOpen()){
                        textPurpose_=TextPurpose::ScrapeTitle;
                        textEntry_.open(tr("Scrape with another name"),scrapeTitleQuery_);
                        textEntry_.showError(tr(scrapeJob_.message().c_str()));
                    }
                    return;
                }
                std::cout<<"Scraper result: "<<scrapeJob_.message()<<std::endl;
                if (scrapeJob_.changedMetadata()) refreshSystems();
                notify(scrapeJob_.clearingMetadata()?(scrapeJob_.succeeded()?"Metadata cleared":"Could not clear metadata"):(scrapeJob_.succeeded()?"Scrape completed":"Scrape stopped or failed"),!scrapeJob_.succeeded());
            }
        }
    }
    updateInformation(now);
    if (optionsMenu_.isOpen() || infoMenu_.isOpen() || logMenu_.isOpen()) return;
    if (systemGameCountDirty_ && navigation_.section()==Navigation::Section::Systems && view_==View::Systems)
        updateSystemGameCount();
}

ControlHints::Context Application::footerContext() const
{
    using Hint=ControlHints::Context;
    if(optionsMenu_.page()==OptionsMenu::Page::Utility){
        if(utility_==Utility::SaveStates)return Hint::SaveStates;
        if(utility_==Utility::FileBusy)return Hint::Busy;
        if(utility_==Utility::Folder)return Hint::FileManager;
        if(utility_==Utility::FileText)return Hint::FileText;
        if(utility_==Utility::FileImage || (utility_==Utility::Archive && archivePage_==ArchivePage::Image))return optionsMenu_.utilityImageFits()?(utility_==Utility::Archive?Hint::ArchiveImageFit:Hint::FileImageFit):Hint::FileImageNative;
        if(utility_==Utility::ManualDocument)return Hint::Manual;
        if(optionsMenu_.isTextViewer())return Hint::TextViewer;
    }
    if(textEntry_.isOpen())return Hint::Busy;
    if(utility_==Utility::Media && optionsMenu_.page()==OptionsMenu::Page::Utility){if(mediaPage_==MediaPage::Busy)return Hint::Busy;if(mediaPage_==MediaPage::Message || mediaPage_==MediaPage::ImportHelp || mediaPage_==MediaPage::EpgDetails)return Hint::Back;if(mediaPage_==MediaPage::Entries)return Hint::MediaChannels;return mediaPage_==MediaPage::Groups?Hint::Media:Hint::Menu;}
    if(utility_==Utility::Archive && optionsMenu_.page()==OptionsMenu::Page::Utility){if(archivePage_==ArchivePage::Busy)return Hint::Busy;if(archivePage_==ArchivePage::Text || archivePage_==ArchivePage::Message)return Hint::Back;return archivePage_==ArchivePage::Results || archivePage_==ArchivePage::Files?Hint::Archive:Hint::Menu;}
    if((utility_==Utility::Achievements || utility_==Utility::AchievementTrophies) && optionsMenu_.isOpen())return Hint::Achievements;
    if(utility_==Utility::Search && optionsMenu_.isOpen())return Hint::Search;
    if(utility_==Utility::ControllerTest && optionsMenu_.isOpen())return Hint::ControllerTest;
    if(logMenu_.isOpen())return logMenu_.isViewer()?Hint::Logs:Hint::Menu;
    if (infoMenu_.isOpen()) {
        switch (infoMenu_.page()) {
        case InfoMenu::Page::QuickInfo:return Hint::Info;
        case InfoMenu::Page::GameInfo:return infoMenu_.expandedArtwork()?Hint::GameArtwork:Hint::GameDetails;
        case InfoMenu::Page::Menu:return Hint::Menu;
        case InfoMenu::Page::Credits:return infoMenu_.fastScrolling()?Hint::CreditsFast:Hint::Credits;
        default:return Hint::Back;
        }
    }
    if (optionsMenu_.isOpen()) {
        switch (optionsMenu_.page()) {
        case OptionsMenu::Page::Confirm:
        case OptionsMenu::Page::UtilityConfirm:
        case OptionsMenu::Page::Firmware:return Hint::Confirm;
        case OptionsMenu::Page::ManualClock:return Hint::DateTimePicker;
        case OptionsMenu::Page::Display:return Hint::Display;
        case OptionsMenu::Page::TimezoneRegion:
        case OptionsMenu::Page::TimezoneCity:return Hint::ZonePicker;
        case OptionsMenu::Page::Stopping:return Hint::Busy;
        case OptionsMenu::Page::Scraping:return Hint::Scraping;
        case OptionsMenu::Page::Result:return Hint::Result;
        case OptionsMenu::Page::Error:
        case OptionsMenu::Page::SystemFormats:return Hint::Back;
        case OptionsMenu::Page::Utility:return optionsMenu_.utilitySelectable()?Hint::Menu:Hint::Back;
        default:return Hint::Menu;
        }
    }
    switch (navigation_.section()) {
    case Navigation::Section::Ports:return Hint::Ports;
    case Navigation::Section::DemoScene:return demoSceneBrowsingCatalog_?Hint::DemoCatalog:Hint::DemoScene;
    case Navigation::Section::FreeGames:return freeGamesBrowsingCatalog_?Hint::FreeGameCatalog:Hint::FreeGames;
    case Navigation::Section::Favorites:return Hint::Favorites;
    case Navigation::Section::Tools:case Navigation::Section::Extra:return Hint::Tools;
    case Navigation::Section::Activity:
        return activityPage_==ActivityPage::Collections?Hint::Activity:activityPage_==ActivityPage::Screenshots?
            (screenshots_.expanded()?Hint::ScreenshotExpanded:Hint::Screenshots):Hint::RecentGames;
    default:return view_==View::Games?Hint::Games:storagePicker_?Hint::Tools:Hint::Systems;
    }
}

void Application::renderContent(int width,int height)
{
    if(navigation_.section()==Navigation::Section::Ports){portsList_.render(renderer_,width,height);}
    else if(navigation_.section()==Navigation::Section::DemoScene){demoSceneList_.render(renderer_,width,height);}
    else if(navigation_.section()==Navigation::Section::FreeGames){freeGamesList_.render(renderer_,width,height);}
    else if (navigation_.section()==Navigation::Section::Favorites) {
        favoriteList_.render(renderer_,width,height);
    } else if(navigation_.section()==Navigation::Section::Activity) {
        if(activityPage_==ActivityPage::Collections)activityMenu_.render(renderer_,width,height);
        else if(activityPage_==ActivityPage::Screenshots)screenshots_.render(renderer_,width,height);
        else if(activitySystems_.empty())shellView_.renderSection(renderer_,width,height,Navigation::Section::Activity);
        else activityList_.render(renderer_,width,height);
    } else if (navigation_.section() != Navigation::Section::Systems) {
        shellView_.renderSection(renderer_, width, height, navigation_.section());
    } else if (view_ == View::Systems) {
        if(!gameTransition_.render(renderer_,width,height,SDL_GetTicks()))systemList_.render(renderer_,width,height);
    } else {
        if (!gameTransition_.render(renderer_,width,height,SDL_GetTicks()))
            gameList_.render(renderer_, width, height);
    }

}

void Application::render()
{
    uiFrameProfiler_.beginDraw();
    if (displaySleeping_) return;
    int width = 0;
    int height = 0;

    configureUiViewport(renderer_);
    getUiViewportSize(renderer_, &width, &height);

    if(width!=typographyWidth_ || height!=typographyHeight_)applyNativeTheme(themeSource_);
    screenEffectRenderer_.begin(renderer_,width,height,screenEffect_);
    const auto background=nativeTheme_.colors.background;
    SDL_SetRenderDrawColor(renderer_,background.r,background.g,background.b,background.a);

    SDL_RenderClear(renderer_);
    TextMotion::beginFrame();
    if(settings_.backgroundGradient && !sleepFadePending_ && !optionsMenu_.isOpen() && !infoMenu_.isOpen() &&
       !logMenu_.isOpen() && !textEntry_.isOpen())
        shellView_.renderBackground(renderer_,width,height,nativeTheme_.ambient,SDL_GetTicks(),
                                    settings_.animationLevel==AnimationLevel::Full && settings_.uiAnimations);

    if(!optionsMenu_.utilityFullScreen()){
        if(!tabTransition_.render(renderer_,width,height,SDL_GetTicks()))renderContent(width,height);
        const bool catalogPage=(navigation_.section()==Navigation::Section::FreeGames && freeGamesBrowsingCatalog_) ||
                               (navigation_.section()==Navigation::Section::DemoScene && demoSceneBrowsingCatalog_);
        if(!catalogPage)shellView_.renderNavigation(renderer_, width, height, navigation_.section(),settings_.hiddenTabs);
    }
    if (infoMenu_.isOpen() || optionsMenu_.isOpen() || logMenu_.isOpen()) {
        TextMotion::beginFrame(); // Covered content must not keep text animation active.
        SDL_SetRenderDrawBlendMode(renderer_,SDL_BLENDMODE_BLEND);
        SDL_SetRenderDrawColor(renderer_,0,0,0,220);
        SDL_Rect shade{0,0,width,height}; SDL_RenderFillRect(renderer_,&shade);
        SDL_SetRenderDrawBlendMode(renderer_,SDL_BLENDMODE_NONE);
        if (logMenu_.isOpen()) logMenu_.render(renderer_,width,height);
        else if (infoMenu_.isOpen()) infoMenu_.render(renderer_,width,height);
        else optionsMenu_.render(renderer_,width,height);
    }
    shellView_.renderFooter(renderer_,width,height,footerContext());
    std::string location;
    switch(navigation_.section()){
    case Navigation::Section::Systems:
        location=tr("SYSTEMS");
        if(view_==View::Games)if(const auto* system=systemList_.selectedSystem())location+=" > "+(system->fullName.empty()?system->name:system->fullName);
        break;
    case Navigation::Section::Favorites:location=tr("FAVORITES");break;
    case Navigation::Section::Activity:
        location=tr("ACTIVITY");
        if(activityPage_!=ActivityPage::Collections)location+=" > "+std::string(tr(activityPage_==ActivityPage::Screenshots?"SCREENSHOTS":"LAST PLAYED"));
        break;
    case Navigation::Section::Ports:location=std::string(tr("X-TRA"))+" > "+tr("Ports");break;
    case Navigation::Section::FreeGames:
        location=std::string(tr("FREE GAMES"))+" > "+tr(freeGamesBrowsingCatalog_?"Catalog":"Installed");break;
    case Navigation::Section::DemoScene:
        location=std::string(tr("DEMO SCENE"))+" > "+tr(demoSceneBrowsingCatalog_?"Catalog":"Installed");break;
    case Navigation::Section::Extra:location=tr("X-TRA");break;
    case Navigation::Section::Tools:location=tr("TOOLS");break;
    }
    if(optionsMenu_.isOpen()){const auto page=optionsMenu_.location();if(!page.empty())location+=" > "+page;}
    else if(infoMenu_.isOpen())location+=" > "+std::string(tr("Quick Info"));
    else if(logMenu_.isOpen())location+=" > "+std::string(tr("Logs"));
    shellView_.renderLocation(renderer_,width,height,location);
    shellView_.renderToast(renderer_,width,height);
    if(textEntry_.isOpen())TextMotion::beginFrame();
    textEntry_.render(renderer_,width,height);
    volumeOverlay_.render(renderer_,width,height);
    screenEffectRenderer_.render(renderer_,width,height,screenEffect_);
    uiFrameProfiler_.beforePresent();SDL_RenderPresent(renderer_);uiFrameProfiler_.presented();
    if (startupSoundPending_) { startupSoundPending_=false;playUiSound(UiSounds::Cue::Startup); }
    if (!bootFramebufferCleared_) {
        bootFramebufferCleared_ = true;
        if (!clearBootFramebuffer(SDL_GetCurrentVideoDriver()))
            std::cerr << "Cannot clear boot framebuffer for display handoff." << std::endl;
    }
    if (!firstPresentationReported_) {
        firstPresentationReported_=true;
        // Once per GUI process, after the complete restored/default view has
        // been submitted and the boot framebuffer handoff has been attempted.
        // This is a software timing marker, not a physical-display measurement.
        const char* sections[]={"systems","favorites","activity","tools","free-games","demoscene","x-tra","ports"};
        static_assert(std::size(sections)==static_cast<unsigned>(Navigation::Section::Ports)+1);
        const auto elapsed=std::chrono::duration_cast<std::chrono::microseconds>(
            std::chrono::steady_clock::now()-initializationStarted_).count();
        std::cout<<"Launcher ready: section="<<sections[static_cast<int>(navigation_.section())]
            <<" view="<<(navigation_.section()==Navigation::Section::Systems?(view_==View::Games?"games":"systems"):"section")
            <<" visible_systems="<<systems_.size()<<" initialize_to_present_ms="<<elapsed/1000.0<<std::endl;
    }
}
