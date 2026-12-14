#pragma once
#include <unordered_set>
#include "../../components/system-service/media/MediaStore.h"
#include "../../components/system-service/media/MediaPlayer.h"
#include "platform/DisplaySleep.h"
#include "platform/BrightnessService.h"
#include "platform/StorageTools.h"
#include "platform/GameStorages.h"
#include "ui/ScreenshotView.h"
#include "platform/BatteryMonitor.h"
#include "platform/HapticFeedback.h"
#include "audio/UiSounds.h"
#include "audio/BackgroundMusic.h"
#include "IdleTimer.h"
#include "NavigationRepeat.h"
#include "HoldToExit.h"
#include "model/System.h"
#include "app/Navigation.h"
#include "ui/ShellView.h"
#include "ui/GameListView.h"
#include "ui/GameListTransition.h"
#include "ui/UiFrameProfiler.h"
#include "ui/SystemListView.h"
#include "ui/OptionsMenu.h"
#include "ui/InfoMenu.h"
#include "ui/ScreenEffect.h"
#include "ui/LogMenu.h"
#include "platform/TimeService.h"
#include "launch/LauncherSession.h"
#include "launch/ScrapeJob.h"
#include "launch/CoreServiceClient.h"
#include "launch/ServiceJob.h"
#include "../../components/system-service/media/Epg.h"
#include "ui/TextEntry.h"
#include "ui/NativeTheme.h"
#include "audio/DiagnosticTone.h"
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
    void showGameError(int code, bool isPort=false);
    void showForcedExit();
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
    void refreshController();
    void handleKey(SDL_Keycode key);
    void handleControllerButton(Uint8 button);
    void selectSystem();
    void switchSection(int direction);
    void enterCurrentTab(bool chooseStorage=true);
    void openLauncherSettings();
    void openTabVisibility(int selected=0);
    void navigateSystem(int direction);
    void applyAnimationSettings();
    void cancelUiMotion();
    void rememberGameSelection();
    void selectGame();
    void goBack();
    bool createDisplay();
    void destroyDisplay();
    bool launchGame(const System& system, const Game& game, bool firmwareAcknowledged=false,int resumeSlot=-1,const std::string& resumeState={},const LaunchRequest* preparedRequest=nullptr);
    struct PendingArcadeLaunch {System system;Game game;LaunchRequest request;int resumeSlot=-1;std::string resumeState;};
    std::optional<PendingArcadeLaunch> pendingArcadeLaunch_;
    ServiceJob arcadeCheckJob_;
    bool startArcadeCheck(const System&,const Game&,const LaunchRequest&,int,const std::string&);
    void updateArcadeCheck();
    std::optional<std::pair<System,Game>> pendingFirmwareLaunch_;
    void update();
    void render();
    void renderContent(int width,int height);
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
    void syncBackgroundMusic();
    void applyMusicSettings(const LauncherSettings& candidate);
    void openContextMenu();
    std::pair<const System*,const Game*> contextGame() const;
    void loadFavorites();
    void selectFavorite();
    void loadActivity();
    void selectActivity();
    void openStatePicker(const System& system,const Game& game,const CoreSelection& slots);
    void updateStatePreview();
    void openStateActions();
    void restoreStatePicker();
    std::vector<StateSlot> stateSlots_;
    int pendingStateSelection_=0;
    std::optional<std::pair<System,Game>> statePickerGame_;
    int pendingResumeSlot_=-1;
    std::string pendingResumeState_;
    void enterActivity();
    bool screenshotZoomTriggerDown_=false;
    void loadScreenshots(bool refresh = false);
    void openActivityActions();
    bool handleActivityActions(OptionsMenu::Request request);
    void finishActivityAction();
    bool activityDeleteAll_=false;
    std::filesystem::path activityDeletePath_;
    std::string activityDeleteSystem_;
    void prepareStorageRoots();
    void refreshGameStorages();
    void showStoragePicker();
    void chooseGameStorage(const std::string& id);
    void openBiosSource();
    bool canPrepareSd2() const;
    std::vector<std::string> biosSourceIds_;
    void startSd2Probe(bool automatic=false);
    void handleSd2Reply(pugi::xml_node root);
    void confirmSd2Erase();
    void showSd2Partitions();
    std::vector<std::pair<std::string,std::string>> sd2Partitions_;
    std::size_t sd2Partition_=0;
    bool sd2CanFormat_=false;
    std::string sd2Token_,sd2Device_,sd2Size_,sd2Distro_;
    bool sd2StartupPending_=true,sd2Automatic_=false,sd2Formatting_=false;

    void offerForeignStorage();
    bool handleStorageUtility(OptionsMenu::Request request);
    std::vector<GameStorage> gameStorages_,populatedStorages_;
    std::vector<System> baseSystems_,storageChoices_;
    std::filesystem::path originalSystemsConfigPath_;
    std::optional<GameStorage> pendingForeignStorage_;
    std::string declinedForeignCard_,activeStorageLabel_;
    bool storagePicker_=false,storageChosen_=false,gameStorageReadOnly_=false,gameStorageAvailable_=true;

    void openScripts();
    void startScriptRequest(const std::string& operation);
    void handleScriptReply(pugi::xml_node root);
    bool handleScriptUtility(OptionsMenu::Request request);
    struct ScriptBundle {std::string id,name,version,description,token;std::filesystem::path root;std::string storage;};
    std::vector<ScriptBundle> scriptBundles_;
    std::filesystem::path scriptRoot_;
    std::string scriptDirectory_,scriptReturnId_;
    int scriptMenuSelection_=0;
    std::size_t scriptSelected_=0,scriptListingRoot_=0;
    std::vector<StorageEntry> scriptListingRoots_;
    void openMedia();
    void showMedia();
    void startMedia(const std::string& operation,const std::string& source={});
    void handleMediaReply(pugi::xml_node root);
    void updateMediaProgress();
    std::uint64_t mediaProgress_=UINT64_MAX;
    bool handleMediaUtility(OptionsMenu::Request request);
    bool handleMediaKey(SDL_Keycode key);
    void playMedia(const std::string& source,const std::string& title,bool singleItem=false);
    enum class MediaPage { Home,Settings,Imports,Groups,Entries,Manage,Busy,Message,ImportHelp,EpgSettings,EpgSources,EpgCountries,EpgDetails };
    MediaPage mediaPage_=MediaPage::Home,mediaReturn_=MediaPage::Home;
    struct MediaSource {std::string id,name;std::filesystem::path root;std::string storage,importFile,source;};
    std::vector<StorageEntry> mediaListingRoots_;
    std::vector<std::filesystem::path> mediaImportRoots_;
    std::filesystem::path mediaCacheRoot_;
    std::size_t mediaListingRoot_=0;
    bool mediaListing_=false,mediaOpenImported_=false;
    std::vector<MediaSource> mediaSources_;
    std::vector<std::string> mediaImports_;
    media::Playlist mediaPlaylist_;
    ServiceJob mediaEpgJob_;
    media::EpgData mediaEpg_;
    std::string mediaEpgOperation_,mediaEpgId_,mediaEpgChoice_,mediaEpgSourceLabel_,mediaEpgCountry_;
    std::vector<MediaSource> mediaEpgChoices_,mediaEpgCountries_;
    bool mediaEpgEnabled_=false,mediaEpgConfigured_=false,mediaEpgManual_=false,mediaEpgFailed_=false,mediaEpgInvalidated_=false,mediaPlaying_=false;
    std::int64_t mediaEpgUpdated_=0,mediaEpgAttempt_=0;
    Uint32 mediaEpgTick_=0;
    int mediaDetailSelection_=0;
    void startMediaEpg(const std::string& operation,const std::string& value={},bool manual=false);
    void updateMediaEpg();
    void showMediaEpgSettings();
    void showMediaEpgSources();
    void showMediaEpgCountries();
    void showMediaEpgDetails(bool refresh=false);
    std::int64_t mediaEpgDetailCurrent_=0,mediaEpgDetailNext_=0;
    media::NowNext mediaNowNext(const media::MediaEntry& entry)const;

    std::filesystem::path mediaRoot_;
    std::string mediaId_,mediaDirectory_,mediaName_;
    int mediaGroup_=-1,mediaOffset_=0,mediaGroupOffset_=0,mediaGroupSelection_=0,mediaSourceSelection_=0;
    void openArchive();
    void showArchive();
    void startArchive(const std::string& operation);
    void handleArchiveReply(pugi::xml_node root);
    void archiveSearch();
    void confirmArchiveDownload();
    void showArchiveField(const std::string& label,const std::string& value);
    bool handleArchiveUtility(OptionsMenu::Request request);
    bool handleArchiveKey(SDL_Keycode key);
    void updateArchiveProgress();
    enum class ArchivePage { Home,Results,Item,Files,File,Notice,Confirm,Busy,Message,Text,Image };
    ArchivePage archivePage_=ArchivePage::Home,archiveReturn_=ArchivePage::Home,archiveTextParent_=ArchivePage::Home;
    int archiveTextSelection_=0;
    struct ArchiveResult {std::string id,title,creator,date,type;};
    struct ArchiveFile {std::string name,format;std::uint64_t bytes=0;bool known=false;};
    std::vector<ArchiveResult> archiveResults_;
    std::vector<ArchiveFile> archiveFiles_;
    std::vector<std::pair<std::string,std::string>> archiveMetadata_;
    ArchiveFile archiveFile_;
    std::string archiveQuery_,archiveIdentifier_,archiveDirectory_,archiveLoadedQuery_;
    unsigned archiveSearchPage_=1,archiveFilePage_=1,archiveLoadedSearchPage_=1,archiveLoadedFilePage_=1;
    std::uint64_t archiveTotal_=0,archiveFileTotal_=0,archiveProgress_=UINT64_MAX;
    int archiveResultSelection_=0,archiveFileSelection_=0;
    bool archiveWantFiles_=false,archiveViewImage_=false;
    std::filesystem::path archiveRoot_;
    bool fileManagerDirect_=false;
    void openFileManager();
    void showStorageFolder();
    void openAchievements(bool settings);
    void showAchievementSetup(bool expired=false);
    void returnToAchievementActivity(bool load);
    void startAchievementAccount(const std::string& operation,const std::string& secret={});
    void showAchievementAccount();
    void loadAchievementGames(bool refresh=false,unsigned offset=0);
    void loadAchievementTrophies(bool refresh=false);
    void handleAchievementActivity(pugi::xml_node root);
    void showAchievementGames();
    void showAchievementTrophies();
    void selectAchievementPreview();
    void updateAchievementActivity(Uint32 now);
    bool handleAchievementAction(OptionsMenu::Request request);
    struct AchievementGame {unsigned id=0,total=0,earned=0,hardcore=0;std::string title,system;};
    struct EarnedTrophy {unsigned id=0,points=0;std::string title,description,badge,date,preview;bool hardcore=false,unlocked=false;};
    std::vector<AchievementGame> achievementGames_;
    std::vector<EarnedTrophy> earnedTrophies_;
    unsigned achievementOffset_=0,achievementNext_=0,selectedAchievementGame_=0;
    int previewTrophy_=-1;
    Uint32 badgeDue_=0;
    bool achievementMore_=false,achievementActivityPending_=false,achievementReturnToActivity_=false;
    std::filesystem::path achievementConfig_;
    std::string achievementUsername_,pendingAchievementUsername_;
    bool achievementEnabled_=false,achievementConfigured_=false,achievementEncore_=false;
    void openCoreSelection(bool refresh=false);
    void openRetroRunSettings(bool refresh=false);
    void openRuntimeSetting();
    void openCoreOptions(bool restore=false);
    void openInputOptions();
    void handleUtilityRequest(OptionsMenu::Request request);
    void updateUtilities(Uint32 now);
    void updateFirmware(Uint32 now);
    void openFirmwareUpdates();
    void showFirmwareUpdates();
    void startFirmwareJob(std::string operation);
    bool handleFirmwareRequest(OptionsMenu::Request request);
    void openSearch();
    void openFileActions();
    void showFileDetails();
    void startFileRequest(const std::string& operation,const std::filesystem::path& path={},const std::filesystem::path& destination={},bool overwrite=false);
    void handleFileReply(pugi::xml_node root);
    void updateFileProgress();
    bool handleFileUtility(OptionsMenu::Request request);
    bool handleFileKey(SDL_Keycode key);
    void showFileContents();
    void refreshFileRows();
    void runNextFileOperation();
    std::uint64_t fileProgress_=UINT64_MAX;
    void submitSearch(const std::string& query);
    void selectSearchResult();
    void handleTextResult(TextEntry::Result result);
    void submitText(const std::string& value);
    void awaitTextSubmission(ServiceJob& job);
    bool finishTextSubmission(ServiceJob& job,pugi::xml_node root);
    void updateServiceJob();
    void openNetwork();
    void openCoreUpdates(const std::string& operation="cores-status");
    bool handleCoreUpdateUtility(OptionsMenu::Request request);
    void handleCoreUpdateReply(pugi::xml_node root);
    struct CoreUpdate {std::string system,title,file,version,installedVersion;bool stable=false,override=false,rollback=false,update=false;};
    std::vector<CoreUpdate> coreUpdates_;
    std::vector<std::string> coreUpdateActions_;
    std::string pendingCoreUpdateOperation_;
    int coreUpdateSelected_=0;
    void openControls(const std::string& operation="controls-status",const std::string& value={});
    std::vector<std::string> controlKeys_,controlLabels_,controlValues_,controlChoices_;
    int controlSelected_=0;
    void openManual();
    void startManual(const std::string& operation="manual-find");
    void openManualSettings();
    void changeManualZoom(int direction);
    void applyManualZoom();
    unsigned manualZoomStep_=0,manualRasterScale_=1;
    SDL_Point manualZoomPan_{0,0};
    void saveManualAccount(const std::string& secret,bool remove=false);
    bool handleManualText(const std::string& value);
    bool manualAccountKnown_=false,manualAccountConfigured_=false;
    std::string manualUsername_;
    void showManualNotice(bool fromSettings);
    bool handleManualUtility(OptionsMenu::Request request);
    bool handleManualKey(SDL_Keycode key);
    void handleManualReply(pugi::xml_node root);
    std::optional<std::pair<System,Game>> manualGame_;
    std::filesystem::path manualPath_;
    unsigned manualPage_=1,manualPages_=1;
    bool manualFallback_=false,manualNoticeView_=false,manualFromSettings_=false;
    void enterDemoScene();
    void startDemoScene(const std::string& operation,const std::string& value={});
    void handleDemoSceneReply(pugi::xml_node);
    bool handleDemoSceneKey(SDL_Keycode);
    bool handleDemoSceneUtility(OptionsMenu::Request);
    void showDemoSceneOptions();
    void showDemoSceneLibrary();
    void openDemoSceneCatalog();
    bool demoSceneBrowsingCatalog_=false;
    void showDemoSceneDownload();
    void showDemoSceneDestinations();
    void updateDemoScene();
    struct DemoCatalogItem {std::string id,name,date,developer,description,license,licenseUrl,source,notice,path,image;std::uint64_t bytes=0;bool installed=false,video=false,hasPreview=false;};
    std::vector<DemoCatalogItem> demoSceneCatalog_;
    std::vector<Game> demoSceneLocalGames_;
    std::string demoSceneCatalogId_,demoSceneDestination_,demoSceneDestinationLabel_,demoScenePreviewId_,demoScenePreviewSelection_;
    Uint32 demoScenePreviewAt_=0;
    struct DemoDestination {std::string label;std::filesystem::path path;bool readOnly=false;};
    std::vector<DemoDestination> demoSceneDestinations_;
    std::unordered_set<std::string> demoScenePreviewTried_;
    std::uint64_t demoSceneProgress_=UINT64_MAX;
    unsigned demoSceneProgressEvent_=0;
    void enterPorts();
    bool handlePortsKey(SDL_Keycode);
    bool handlePortsUtility(OptionsMenu::Request);
    void openPortsOptions();
    void launchPort(bool manager=false);
    GameListView portsList_;System portsSystem_;
    bool portsInitialized_=false;
    std::string portsRoot_,portsResume_;
    std::vector<std::pair<std::string,std::filesystem::path>> portsFolders_;
    GameListView demoSceneList_;System demoSceneSystem_;
    bool demoSceneInitialized_=false,demoSceneLoaded_=false;
    std::string demoSceneRoot_,demoSceneSelection_,demoSceneResume_;
    enum class DemoPage { Busy,Options,Message,Download,Remove,Destination,DestinationError };DemoPage demoScenePage_=DemoPage::Busy;
    std::map<std::string,std::uint64_t> demoScenePlayed_;
    std::map<std::string,std::string> demoSceneErrors_;
    void enterFreeGames();
    void showFreeGames();
    void openFreeGamesCatalog();
    bool freeGamesBrowsingCatalog_=false;
    void startFreeGames(const std::string&,bool busy=true,const std::string& key={},const std::string& value={});
    void handleFreeGamesReply(pugi::xml_node);
    bool handleFreeGamesKey(SDL_Keycode);
    bool handleFreeGamesUtility(OptionsMenu::Request);
    void openFreeGamesOptions();
    void updateFreeGames(Uint32);
    struct FreeGameItem {std::string id,title,system,systemName,description,genre,developer,license,licenseUrl,notice,source,path,image,version;bool installed=false,update=false;std::uint64_t bytes=0;};
    enum class FreeGamesPage { Options,Filter,Settings,Details,Busy,Confirm,Remove,Result };
    FreeGamesPage freeGamesPage_=FreeGamesPage::Options;
    std::vector<FreeGameItem> freeGames_;
    std::vector<std::pair<std::string,std::string>> freeGamesSystems_;
    GameListView freeGamesList_;System freeGamesSystem_;
    std::string freeGamesFilter_,freeGamesQuery_,freeGamesUrl_,freeGamesSelected_,freeGamesSelection_,freeGamesPreviewId_,freeGamesRestorePath_;
    unsigned freeGamesOffset_=0,freeGamesTotal_=0;Uint32 freeGamesSelectionAt_=0;
    std::uint64_t freeGamesLastProgress_=UINT64_MAX,freeGamesEvent_=0;std::string freeGamesPhase_;
    bool freeGamesInitialized_=false,freeGamesLoaded_=false,freeGamesBusy_=false,freeGamesReinstall_=false,freeGamesOnline_=true,freeGamesEnabled_=true;
    void openEmulatorTests();
    void startEmulatorTests(const std::string& operation);
    void handleEmulatorTestsReply(pugi::xml_node root);
    bool handleEmulatorTestsUtility(OptionsMenu::Request request);
    void showEmulatorTests();
    void updateEmulatorTestsProgress();
    struct EmulatorTestItem {std::string id,system,name,description,license,source,bios,reason,status,core,seconds,exit,signal,diagnostic;};
    std::vector<EmulatorTestItem> emulatorTests_;
    std::vector<std::pair<std::string,std::string>> emulatorTestSystems_;
    EmulatorTestItem emulatorTest_;
    enum class TestPage { List,Details,Confirm,Busy,Result };
    TestPage testPage_=TestPage::List;
    std::string testPending_,testMessage_,testNotice_,testPhase_;
    bool testBatch_=false;
    std::uint64_t testProgress_=UINT64_MAX,testEvent_=0;
    void openBackup();
    void showBackup();
    void startBackup(const std::string& operation,const std::string& secret={});
    void backupQuestion(const std::string& operation,const std::string& title,const std::string& body);
    bool handleBackupUtility(OptionsMenu::Request request);
    bool handleBackupText(const std::string& value);
    void handleBackupReply(pugi::xml_node root);
    void updateBackupProgress();
    enum class BackupPage { Home,Create,Destination,Restore,Accounts,List,Details,RestoreContents,Providers,Account,AccountForm,Confirm,Busy,Choice,Trust,Message };
    struct BackupItem { std::string id,device,categories,location,account;std::uint64_t created=0,bytes=0;unsigned count=0;bool managed=false,readable=false,cloud=false; };
    struct BackupAccount { std::string id,name,provider;bool connected=false; };
    struct BackupProvider { std::string id,name;bool browser=false; };
    struct BackupCategory { std::string id,label;bool available=false,selected=false; };
    BackupPage backupPage_=BackupPage::Home,backupReturn_=BackupPage::Home;
    std::vector<BackupItem> backupItems_;
    std::vector<BackupAccount> backupAccounts_;
    std::vector<BackupProvider> backupProviders_;
    std::vector<BackupCategory> backupCategories_;
    BackupItem backupItem_;
    BackupAccount backupAccount_;
    BackupProvider backupProvider_;
    std::vector<std::string> backupChoices_,backupChoiceLabels_;
    std::string backupPending_,backupMessage_,backupPhase_,backupDestination_,backupListAccount_,backupListMode_;
    std::string backupFriendly_,backupAddress_,backupPort_="22",backupUser_,backupPassword_;
    int backupField_=0;
    std::uint64_t backupProgress_=UINT64_MAX,backupEvent_=0;
    bool backupCommit_=false,backupUpload_=false,backupRecoveryPending_=false,backupConfigure_=false;
    std::string backupRecoveryError_;
    void applyNavigationHints();
    void openNativeThemes();
    std::size_t selectedThemeTrack() const;
    void refreshThemeTrackName();
    void openThemeTracks();
    void openFrontendSettings();
    void openFrontendThemes(bool standalone);
    void applyThemeSelection(const std::string& frontend);
    std::string frontendTheme_="follow",pendingNativeTheme_,frontendSettingKey_;
    bool frontendThemeStandalone_=true;
    ScreenEffect screenEffectRenderer_;
    std::string screenEffect_="off",fontSize_="normal";
    int typographyWidth_=0,typographyHeight_=0;
    bool handleNativeThemeUtility(OptionsMenu::Request request);
    void applyNativeTheme(const NativeTheme& theme);
    NativeTheme nativeTheme_,themeSource_;
    std::vector<NativeTheme> nativeThemes_;
    void openClock(const std::string& operation="clock-status");
    bool clockAutomatic_=true;
    std::string clockLocal_,pendingClock_;
    void showNetwork();
    void showNetworkDetail();
    void showNetworkAccess();
    void startNetworkAccess(const std::string& operation, const std::string& value={}, const std::string& secret={});
    void handleNetworkAccessReply(pugi::xml_node root);
    void startNetwork(const std::string& operation,const std::string& secret={});
    void handleSystemServiceReply(pugi::xml_node root);
    void openDiagnostics(int selected=0);
    void showPowerDiagnostics();
    unsigned powerRevision_=0;
    void openControllerTest();
    void openAudio(bool fromSettings=false);
    void updateDiagnostics(Uint32 now);
    bool handlePlatformUtility(OptionsMenu::Request request);
    void showAudio();
    void openDeviceVolume();
    void requestAudio(const std::string& operation,int percent=-1);
    enum class Utility { None,TabVisibility,Ports,PortsInfo,PortsFolders,Sd2Actions,Sd2Partitions,Sd2MountConfirm,Sd2Mount,Sd2Probe,Sd2Confirm,Sd2Erase,Sd2Format,Sd2Result,BiosSource,ForeignStorage,DemoScene,FreeGames,LaunchError,EmulatorTests,ActivityActions,ActivityConfirm,ActivityBusy,Media,Archive,ManualSettings,ManualLanguage,ManualNotice,ManualBusy,ManualResult,ManualDocument,ManualExit,BackupMenu,BackupSourceRoot,BackupTargetRoot,BackupContents,BackupRemotes,BackupConfirm,BackupBusy,BackupResult,Scripts,ScriptBusy,ScriptResult,ScriptConfirm,Roots,Folder,File,FileActions,FileText,FileImage,FileBusy,FileConfirm,FileExit,NativeThemes,ThemeTracks,NativeThemeConfirm,FontSizes,ScreenEffects,FrontendThemes,FrontendSettings,FrontendSetting,ClockSettings,ClockConfirm,Controls,ControlChoice,ControlReset,CoreUpdateList,CoreUpdateActions,CoreUpdateConfirm,Achievements,AchievementsSettings,Cleaning,CleanupResult,CoreSelection,RetroRunSettings,RuntimeSetting,CoreOptions,InputOptions,Search,Network,NetworkList,NetworkDetail,NetworkAccess,NetworkDiagnostics,Diagnostics,PowerDiagnostics,ControllerTest,SoundTest,AudioSettings,AudioVolume,MusicVolume,EffectsVolume,SaveStates,StateActions,StateInfo,StateCompatibilityPrompt,AchievementTrophies,AchievementsPrompt,ControllerPrompt, FirmwareUpdates, ScrapeTitleResults };
    TextEntry textEntry_;
    ServiceJob* textSubmission_=nullptr;
    enum class TextPurpose { ScrapeTitle, DemoScenePath,FreeGamesSearch,FreeGamesUrl,MediaSource,MediaEpgSource,MediaRename,FileExtractFolder,ArchiveQuery,ManualUsername,ManualPassword,Search,WifiPassword,NetworkHostname,SshPassword,SambaPassword,AchievementUsername,AchievementPassword,FileRename,FileNewFolder,FileNewText,BackupAccountField,BackupAccountRename };
    void startScrapeTitle(const std::string& value,bool apply);
    std::string scrapeTitleSystem_,scrapeTitleRom_,scrapeTitleQuery_;
    bool scrapeTitleSearching_=false;
    TextPurpose textPurpose_=TextPurpose::Search;
    ServiceJob serviceJob_, firmwareJob_;
    std::string firmwareOperation_, firmwareState_, firmwareVersion_, firmwareError_;
    std::uint64_t firmwareBytes_=0, firmwareRequired_=0, firmwareFree_=0, firmwareRemaining_=0, firmwareGamesFree_=0;
    Uint32 nextFirmwareCheck_=10000;
    int firmwarePercent_=-1;
    bool firmwarePrompt_=false, firmwareDeferred_=false, firmwareReadyPrompt_=false;
    std::filesystem::path libraryServiceExecutable_,systemServiceExecutable_;
    std::string serviceOperation_,searchQuery_;
    bool searchDirty_=false;
    struct SearchResult {std::string system,path,title;};
    std::vector<SearchResult> searchResults_;
    struct WifiNetwork {std::string id,name,state,security;unsigned strength=0;bool remembered=false;};
    std::vector<WifiNetwork> networks_;
    std::size_t selectedNetwork_=0;
    std::string hostname_, localAddress_;
    bool sshEnabled_=false, discoveryEnabled_=false, sambaEnabled_=false;
    bool discoveryAvailable_=false, sambaAvailable_=false;
    bool wifiPowered_=false,audioFromSettings_=false;
    int audioVolume_=-1,audioSelection_=0;
    bool audioEnabled_=false;
    Uint32 diagnosticPolled_=0;
    HoldToExit diagnosticExit_;
    DiagnosticTone diagnosticTone_;
    std::filesystem::path coreServiceExecutable_;
    std::string coreSelectionSystem_,coreSelectionRom_;
    std::vector<CoreChoice> coreChoices_;
    std::vector<RuntimeSetting> runtimeSettings_;
    std::vector<RuntimeSetting> coreSettings_,inputSettings_;
    bool runtimeSettingIsInput_=false;
    std::string coreOptionGroup_,coreGraphicsKey_;
    std::vector<std::string> coreOptionGroups_;
    int runtimeReturnSelection_=0,coreGroupSelection_=0;
    bool runtimeSettingIsCore_=false;
    std::string runtimeSettingKey_,runtimeSettingLabel_;
    std::vector<RuntimeChoice> runtimeChoices_;
    Utility utility_=Utility::None;
    std::vector<StorageEntry> storageRoots_;
    StorageListing storageListing_;
    std::filesystem::path storageRoot_,storageFolder_;
    struct FileTask {std::string operation;std::filesystem::path root,path,destination;bool overwrite=false;};
    std::vector<FileTask> fileTasks_;
    std::vector<StorageEntry> fileClipboard_;
    std::filesystem::path fileClipboardRoot_,fileSelected_;
    std::vector<std::filesystem::path> fileMarked_;
    std::vector<std::string> fileActions_;
    bool fileCut_=false;
    std::size_t fileCompleted_=0;
    int fileReturnSelection_=0;
    std::unordered_map<std::string,int> fileFolderSelection_;
    MacMetadataCleanup macCleanup_;
    std::size_t cleanupRemoved_=0,cleanupSkipped_=0;
    Uint32 cleanupPolled_=0;

    SDL_Window* window_;
    SDL_Renderer* renderer_;
    SDL_GameController* controller_;
    HapticFeedback hapticFeedback_;
    UiSounds uiSounds_;
    std::optional<Uint32> lastArtworkEffect_;
    BackgroundMusic backgroundMusic_;
    enum class MusicMode { Off, Background, Credits };
    MusicMode musicRequested_=MusicMode::Off;
    bool startupSoundPending_=true;
    bool running_;
    bool redraw_ = true;
    DisplaySleep displaySleep_;
    BrightnessService brightness_;
    unsigned brightnessModifiers_=0;
    Uint32 brightnessPolled_=0;
    int brightnessFeedback_=-1;
    BatteryMonitor batteryMonitor_;
    IdleTimer idle_;
    NavigationRepeat navigationRepeat_;
    bool windowFocused_=true;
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
    bool activityGameList()const{return activityPage_==ActivityPage::Recent;}
    ActivityPage loadedActivityPage_=ActivityPage::Collections;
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
    UiFrameProfiler uiFrameProfiler_;
    GameListTransition gameTransition_;
    GameListTransition tabTransition_;
    OptionsMenu optionsMenu_;
    InfoMenu infoMenu_;
    SystemInfoService systemInfo_;
    InfoMenu::Page informationPage_=InfoMenu::Page::Closed;
    Uint32 informationSampled_=0;
    std::uint64_t informationRevision_=0;
    void updateInformation(Uint32 now);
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
