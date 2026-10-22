#pragma once
#include <SDL.h>
#include <SDL_ttf.h>
#include <array>
#include <deque>
#include "TextRenderer.h"
#include "MenuItemVisual.h"
#include "model/ThemeOptions.h"
#include "model/DateTimeOptions.h"
#include <vector>
#include <string>

class OptionsMenu {
public:
    enum class Action { Up, Down, Left, Right, Accept, Back };
    enum class Page { Closed, Options, Confirm, Stopping, Error, Scraping, Result, Restart, Language, ScrapeMode, Context, Settings, Theme, DisplaySleep, Transitions, Firmware, DateTime, TimezoneRegion, TimezoneCity, Display, Utility, UtilityConfirm, SystemFormats };
    enum class Request { None, RestartLauncher, Reboot, PowerOff, Scrape, Refresh, CancelScrape, ToggleAnimations, ChangeLanguage, ToggleFavorite, ToggleMetadata, SetTransition, SetDisplaySleep, ToggleUiSounds, ToggleVibration, ContinueLaunch, ShowMetadata, ClearGameMetadata, ClearSystemMetadata, OpenDateTime, CycleDateFormat, ToggleClockFormat, SetTimezone, BrightnessDown, BrightnessUp, UtilitySelect, UtilityBack, ConfirmUtility, OpenAchievementsSettings, ToggleCoverStyle, ShowSystemFormats };
    ~OptionsMenu() { shutdown(); }
    void setThemeColors(const ThemeColors& colors) { colors_=colors;clearTextures(); }
    void open();
    void openFirmware(const std::string& message);
    void close();
    void openQuick();
    void openSettings(const std::string& language);
    void openUtility(std::string title,std::vector<std::string> rows,bool selectable=true);
    void confirmUtility(const std::string& question){utilityQuestion_=question;page_=Page::UtilityConfirm;selected_=0;}
    int utilitySelection()const{return selected_;}
    bool utilitySelectable()const{return utilitySelectable_;}
    void openContext(bool system, bool favorite = false, bool hasMetadata = false);
    void openLanguage(const std::string& language);
    void openSystemFormats(const std::string& systemName,const std::vector<std::string>& extensions);
    void setBrightness(int percent) { brightness_=percent; }
    void openDateTime(bool clock24Hour,DateFormat format,const std::vector<std::string>& zones,const std::string& current);
    void setClockStyle(bool clock24Hour,DateFormat format){clock24Hour_=clock24Hour;dateFormat_=format;}
    void setTimezoneName(const std::string& value){timezone_=value;}
    const std::string& selectedTimezone()const{return pendingTimezone_;}
    std::string selectedLanguage() const;
    bool overwriteScraped() const { return overwriteScraped_; }
    void pageList(int direction,int width,int height);
    Request handle(Action action); // Restart, power and scrape actions require confirmation.
    bool isOpen() const { return page_ != Page::Closed; }
    Page page() const { return page_; }
    void stopping() { page_ = Page::Stopping; }
    void failed() { page_ = Page::Error; }
    void showScrape(const std::string& message,bool clearing = false);
    bool scrapeSingleGame() const { return singleGame_; }
    void updateScrape(const std::string& message, bool running);
    void setCoverStyle(CoverStyle style) { coverStyle_=style; }
    void setMetadataVisible(bool visible) { showMetadata_=visible; }
    void setTransition(SystemTransition value) { transition_=value; }
    SystemTransition selectedTransition() const { return pendingTransition_; }
    void setSleepMinutes(unsigned value) { sleepMinutes_=value; }
    unsigned selectedSleepMinutes() const { return pendingSleepMinutes_; }
    void setAnimationsEnabled(bool enabled) { animationsEnabled_=enabled; }
    void setUiSoundsEnabled(bool enabled) { uiSounds_=enabled; }
    void setVibrationEnabled(bool enabled) { vibration_=enabled; }
    void render(SDL_Renderer* renderer, int width, int height);
    void clearTextures();
    void shutdown();
private:
    void text(SDL_Renderer* renderer, int label, int x, int y, int maxWidth, TextAlign align = TextAlign::Center, int maxHeight = 0);
    ThemeColors colors_=defaultThemeColors;
    Page page_ = Page::Closed;
    int selected_ = 0;
    Request pending_ = Request::None;
    TTF_Font* font_ = nullptr;
    bool fontAttempted_ = false;
    std::array<SDL_Texture*, 81> textures_{};
    std::deque<CenteredText> languageText_;
    std::array<CenteredText,6> zoneText_;
    std::vector<std::string> zones_,regions_,zoneChoices_;
    std::string timezone_,region_,pendingTimezone_;
    bool clock24Hour_=true;
    DateFormat dateFormat_=DateFormat::YearMonthDay;
    std::array<CenteredText, 7> values_;
    bool animationsEnabled_ = false, showMetadata_=true;
    CoverStyle coverStyle_=CoverStyle::Flat;
    bool uiSounds_=false;
    bool vibration_=true;
    SystemTransition transition_=SystemTransition::Slide;
    SystemTransition pendingTransition_=SystemTransition::Slide;
    unsigned pendingSleepMinutes_=3;
    unsigned sleepMinutes_=3;
    int brightness_=-1;
    Page languageParent_=Page::Closed;
    std::string currentLanguage_="en";
    bool quick_ = false;
    bool overwriteScraped_ = false;
    bool singleGame_=false,clearing_=false,hasGameMetadata_=false;
    bool contextual_ = false, systemContext_ = false, favoriteContext_ = false;
    SDL_Texture* progressTexture_ = nullptr;
    std::string progress_;
    std::string utilityTitle_,utilityQuestion_;
    std::vector<std::string> utilityRows_;
    bool utilitySelectable_=true;
};
