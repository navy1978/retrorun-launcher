#pragma once
#include "PageRepeat.h"
#include "SettingsSections.h"
#include "ThemePreview.h"
#include "UtilityRowDecoration.h"
#include <algorithm>
#include <SDL.h>
#include <SDL_ttf.h>
#include <array>
#include <deque>
#include "TextRenderer.h"
#include "FileRowIcon.h"
#include "DateTimePicker.h"
#include "ScrollingParagraph.h"
#include "FramedImage.h"
#include <filesystem>
#include "MenuItemVisual.h"
#include "model/ThemeOptions.h"
#include "model/DateTimeOptions.h"
#include <vector>
#include <string>

class OptionsMenu {
public:
    enum class Action { Up, Down, Left, Right, Accept, Back };
    enum class Page { Closed, Options, Confirm, Stopping, Error, Scraping, Result, Restart, Language, ScrapeMode, Context, Settings, Interface, DisplaySleep, Transitions, Firmware, DateTime, TimezoneRegion, TimezoneCity, Display, Utility, UtilityConfirm, ManualClock, SystemFormats, SettingsRoot, Power };
    enum class Request { None, RestartLauncher, Reboot, PowerOff, Scrape, Refresh, CancelScrape, ToggleAnimations, ToggleUiAnimations, ChangeLanguage, ToggleFavorite, ToggleMetadata, ToggleSystemNames, SetTransition, SetDisplaySleep, ToggleUiSounds, ToggleVibration, ContinueLaunch, ShowMetadata, ClearGameMetadata, ClearSystemMetadata, OpenDateTime, CycleDateFormat, ToggleClockFormat, SetTimezone, BrightnessDown, BrightnessUp, UtilitySelect, UtilityBack, ConfirmUtility, OpenAchievementsSettings, ToggleCoverStyle, ShowSystemFormats, ShowCoreSelection,OpenAudio,OpenNetwork,OpenNativeTheme,ToggleHighContrast,OpenClock,ApplyClock,OpenControls,OpenCoreUpdates,OpenManuals,OpenBiosSource,ShowManual,OpenFrontendSettings,OpenScreenEffect,ToggleDeviceAudio,OpenDeviceVolume,OpenFontSize, ToggleBackgroundMusic, OpenMusicVolume, OpenEffectsVolume, OpenThemeTracks, ToggleMusicPriority, ToggleNavigationHints, FindScrapeTitle, ToggleScrapeProvider, OpenSettings, OpenTabVisibility, ToggleBackgroundGradient, ToggleMenuAB };
    ~OptionsMenu() { shutdown(); }
    void setThemeColors(const ThemeColors& colors) { colors_=colors;clearTextures(); }
    void open();
    void openFirmware(const std::string& message,const std::string& acceptLabel={},const std::string& title={});
    void close();
    void openQuick();
    void setFontSize(std::string size){fontSize_=std::move(size);}
    void setScreenEffect(std::string effect){screenEffect_=std::move(effect);}
    void openInterface(int selected=0){open();page_=Page::Interface;selected_=selected;settingsSection_=0;}
    void setUtilityThemePreviews(std::vector<ThemeColors> palettes){utilityThemePalettes_=std::move(palettes);utilityPreviewEnabled_=true;utilityPreviewVisible_=false;}
    void setHighContrast(bool enabled){highContrast_=enabled;}
    void setBackgroundGradient(bool enabled){backgroundGradient_=enabled;}
    void setNavigationHints(bool enabled){navigationHints_=enabled;}
    void setThemeTrackName(std::string name){themeTrackName_=std::move(name);}
    void setNativeThemeName(std::string name){nativeThemeName_=std::move(name);}

    void setMusicSettings(bool enabled,int volume,bool userFirst){
        backgroundMusic_=enabled;musicVolume_=volume;preferUserMusic_=userFirst;
    }
    bool isAudioSettings()const{return page_==Page::Settings && settingsSection_==3;}
    void setEffectsVolume(int percent){effectsVolume_=percent;}
    void setDeviceAudio(int percent,bool enabled){deviceAudioVolume_=percent;deviceAudioEnabled_=enabled;}
    void openSettings(const std::string& language,int selected=-1);
    void openUtility(std::string title,std::vector<std::string> rows,bool selectable=true);
    void openManualClock(const std::string& local){openUtility({},{});clockPicker_.reset(local);page_=Page::ManualClock;selected_=0;}
    std::string manualClockValue()const{return clockPicker_.value();}
    void setUtilityRows(std::vector<std::string> rows){if(rows!=utilityRows_){utilityRows_=std::move(rows);setUtilitySelection(selected_);}}
    void setUtilityDecorations(std::vector<UtilityRowDecoration> styles){utilityDecorations_=std::move(styles);}
    void setUtilityAccents(std::vector<std::string> text){utilityAccents_=std::move(text);}
    void setUtilityIcons(std::vector<FileRowIcon> icons){utilityIcons_=std::move(icons);}
    void setUtilityFullScreen(bool enabled=true){utilityFullScreen_=enabled;}
    void setUtilityImage(std::filesystem::path path){SDL_DestroyTexture(utilityPreview_);utilityPreview_=nullptr;utilityPreviewAttempted_=false;setUtilityPreview(std::move(path),{});utilityImage_=true;utilityImageFit_=true;utilityImageScale_=1;imagePan_={0,0};}
    bool utilityFullScreen()const{return utilityFullScreen_ && (page_==Page::Utility || page_==Page::UtilityConfirm);}
    void setUtilityDescriptions(std::vector<std::string> descriptions, bool compact=false){utilityCompactHelp_=compact;utilityDescriptions_=std::move(descriptions);utilityHelpEnabled_=!utilityHelp_.empty() || std::any_of(utilityDescriptions_.begin(),utilityDescriptions_.end(),[](const std::string& s){return !s.empty();});}
    void setUtilityIntro(std::string text, int lines){utilityIntro_=std::move(text);utilityIntroLines_=lines;}
    void setUtilityHelp(std::string text){utilityHelp_=std::move(text);utilityHelpEnabled_=!utilityHelp_.empty();}
    std::string location() const;
    void setUtilityTitle(std::string title){utilityTitle_=std::move(title);}
    SDL_Point utilityImagePan()const{return imagePan_;}
    void setUtilityImagePan(SDL_Point pan){imagePan_=pan;}
    void setUtilityImageZoom(float scale,bool fit){
        scale=std::clamp(scale,.25f,2.f);
        if(fit || utilityImageFit_)imagePan_={0,0};
        else{const float ratio=scale/utilityImageScale_;imagePan_={int(imagePan_.x*ratio),int(imagePan_.y*ratio)};}
        utilityImageScale_=scale;utilityImageFit_=fit;
    }
    bool utilityImageFits()const{return utilityImageFit_;}
    void toggleUtilityImage(){utilityImageFit_=!utilityImageFit_;imagePan_={0,0};}
    void panUtilityImage(int x,int y){imagePan_.x+=x*24;imagePan_.y+=y*24;}
    void openUtilityText(std::string title,std::string body){openUtility(std::move(title),{},false);utilityBody_=std::move(body);}
    // A rejected operation never started: it must leave the otherwise locked
    // Stopping state rather than keep a permanent "Please wait" overlay.
    void rejectPendingAction(){page_=Page::Closed;pending_=Request::None;pageRepeat_.reset();}
    bool isTextViewer()const{return page_==Page::Utility && (!utilityBody_.empty() || (!utilitySelectable_ && utilityFullScreen_ && !utilityImage_));}
    bool setPageTriggers(bool up,bool down,Uint32 now){const int direction=pageRepeat_.set(isTextViewer() && up,isTextViewer() && down,now);return direction && pageText(direction);}
    bool updatePaging(Uint32 now){const int direction=pageRepeat_.update(now);return isTextViewer() && direction && pageText(direction);}
    void openUtilityQuestion(std::string title,std::string question,std::string acceptLabel,int textRows=3);
    void setUtilityPreview(std::filesystem::path path,std::string caption,bool showImage=true){
        utilityPreviewEnabled_=true;utilityPreviewVisible_=showImage;
        if(path!=utilityPreviewPath_){utilityPreviewPath_=std::move(path);SDL_DestroyTexture(utilityPreview_);utilityPreview_=nullptr;utilityPreviewAttempted_=false;}
        utilityPreviewCaption_=std::move(caption);
    }
    void setUtilityPreviewDetails(std::string title,std::string description){utilityPreviewTitle_=std::move(title);utilityPreviewDescription_=std::move(description);}
    void setUtilityProgress(double progress){utilityProgress_=progress<0?-1:std::clamp(progress,0.0,1.0);}
    void setUtilityActive(int index){utilityActive_=index;}
    void setUtilitySelection(int index){selected_=std::clamp(index,0,std::max(0,int(utilityRows_.size())-1));}
    void setUtilityValues(std::vector<std::string> values,std::vector<bool> active){if(values==utilityValues_ && active==utilityValueActive_)return;utilityValues_=std::move(values);utilityValueActive_=std::move(active);utilityValueWidths_.assign(utilityValues_.size(),-1);}
    void confirmUtility(const std::string& question){utilityQuestion_=question;standaloneQuestion_=false;utilityAcceptLabel_.clear();page_=Page::UtilityConfirm;selected_=0;}
    int utilitySelection()const{return selected_;}
    bool utilitySelectable()const{return utilitySelectable_;}
    void setScreenScraperCovers(bool enabled) { screenScraperCovers_=enabled; }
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
    void showScrape(const std::string& message,bool clearing = false, bool screenScraper = false);
    bool scrapeSingleGame() const { return singleGame_; }
    void updateScrape(const std::string& message, bool running);
    void setCoverStyle(CoverStyle style) { coverStyle_=style; }
    void setSystemNames(bool enabled){systemNames_=enabled;}
    void setMetadataVisible(bool visible) { showMetadata_=visible; }
    void setTransition(SystemTransition value) { transition_=value; }
    SystemTransition selectedTransition() const { return pendingTransition_; }
    void setSleepMinutes(unsigned value) { sleepMinutes_=value; }
    unsigned selectedSleepMinutes() const { return pendingSleepMinutes_; }
    void setUiAnimationsEnabled(bool enabled) { uiAnimations_=enabled; }
    void setAnimationLevel(AnimationLevel level){animationLevel_=level;}
    void setAnimationsEnabled(bool enabled) { animationsEnabled_=enabled; }
    void setSwapMenuAB(bool enabled) { swapMenuAB_=enabled; }
    void setUiSoundsEnabled(bool enabled) { uiSounds_=enabled; }
    void setVibrationEnabled(bool enabled) { vibration_=enabled; }
    void render(SDL_Renderer* renderer, int width, int height);
    void clearTextures();
    void shutdown();
private:
    bool pageText(int direction){const int selected=selected_,offset=progressText_.offset();pageList(direction,viewportWidth_,viewportHeight_);return selected_!=selected || progressText_.offset()!=offset;}
    PageRepeat pageRepeat_;
    int viewportWidth_=640,viewportHeight_=480;
    void text(SDL_Renderer* renderer, int label, int x, int y, int maxWidth, TextAlign align = TextAlign::Center, int maxHeight = 0);
    // Come text(), ma con un colore esplicito: serve ai pulsanti Si/No dove
    // la scritta deve contrastare col riempimento del pulsante selezionato.
    void textInk(SDL_Renderer* renderer, int label, int x, int y, int maxWidth, TextAlign align, int maxHeight, SDL_Color ink);
    std::string confirmationPrimary_,confirmationCancel_;
    int confirmationTextWidth_=0;
    ThemeColors colors_=defaultThemeColors;
    Page page_ = Page::Closed;
    int selected_ = 0;
    Request pending_ = Request::None;
    TTF_Font* font_ = nullptr;
    TTF_Font* headingFont_=nullptr;
    bool fontAttempted_ = false;
    std::array<CenteredText, 100> textures_;
    std::deque<CenteredText> languageText_;
    std::array<CenteredText,32> zoneText_;
    std::array<CenteredText,32> accentText_;
    std::vector<std::string> utilityAccents_;
    std::vector<std::string> zones_,regions_,zoneChoices_;
    std::string timezone_,region_,pendingTimezone_;
    bool clock24Hour_=true;
    DateFormat dateFormat_=DateFormat::YearMonthDay;
    std::array<CenteredText, 32> values_;
    AnimationLevel animationLevel_=AnimationLevel::Full;
    bool uiAnimations_=true;
    bool systemNames_=false;
    bool highContrast_=false;
    bool animationsEnabled_ = false, showMetadata_=true;
    CoverStyle coverStyle_=CoverStyle::Flat;
    bool uiSounds_=false;
    bool swapMenuAB_=false;
    bool vibration_=true;
    SystemTransition transition_=SystemTransition::Slide;
    SystemTransition pendingTransition_=SystemTransition::Slide;
    unsigned pendingSleepMinutes_=3;
    unsigned sleepMinutes_=3;
    int brightness_=-1;
    int settingsSection_=0;
    bool powerConfirmation_=false;
    Page languageParent_=Page::Closed;
    std::string currentLanguage_="en";
    bool quick_ = false;
    bool settingsFromQuick_ = false;
    bool screenScraperCovers_ = false, activeScreenScraper_ = false;
    bool overwriteScraped_ = false;
    bool singleGame_=false,clearing_=false,hasGameMetadata_=false;
    bool contextual_ = false, systemContext_ = false, favoriteContext_ = false;
    std::string progress_;
    bool backgroundMusic_=true,preferUserMusic_=true;
    int musicVolume_=90,effectsVolume_=80;
    int deviceAudioVolume_=-1;bool deviceAudioEnabled_=false;
    std::string fontSize_="normal";
    std::string screenEffect_="off";
    bool backgroundGradient_=true;
    bool navigationHints_=true;
    std::string nativeThemeName_="Neon Red",themeTrackName_;
    std::string utilityTitle_,utilityQuestion_,utilityAcceptLabel_,utilityBody_,utilityHelp_,utilityIntro_;
    int utilityIntroLines_=0;
    std::vector<ThemeColors> utilityThemePalettes_;
    ThemePreview themePreview_;
    std::vector<std::string> utilityDescriptions_;
    bool utilityHelpEnabled_=false,utilityCompactHelp_=false;
    int utilityHelpHeight() const {
        if(page_!=Page::Utility || !utilityHelpEnabled_)return 0;
        auto* helpFont=previewFont_?previewFont_:font_;
        const int lineHeight=helpFont?TTF_FontLineSkip(helpFont):UiStyle::secondary+3;
        return (utilityCompactHelp_?2:3)*lineHeight+12;
    }
    int utilityVisibleLimit() const {
        return utilityFullScreen_?32:6;
    }
    ScrollingParagraph utilityHelpText_;
    int utilityQuestionRows_=3;
    bool standaloneQuestion_=false;
    CenteredText utilityAcceptText_,utilityTitleText_;
    std::filesystem::path utilityPreviewPath_;
    SDL_Texture* utilityPreview_=nullptr;
    bool utilityFullScreen_=false,utilityImage_=false,utilityImageFit_=true;
    float utilityImageScale_=1;
    SDL_Point imagePan_{0,0};
    bool utilityPreviewEnabled_=false,utilityPreviewAttempted_=false,utilityPreviewVisible_=true;
    double utilityProgress_=-1;
    std::string utilityPreviewCaption_;
    std::string utilityPreviewTitle_,utilityPreviewDescription_;
    CenteredText previewCaption_,previewTitle_;
    ScrollingParagraph previewDescription_,progressText_;
    TTF_Font* previewFont_=nullptr;
    FramedImage previewFrame_;
    std::vector<std::string> utilityRows_;
    std::vector<UtilityRowDecoration> utilityDecorations_;
    std::vector<FileRowIcon> utilityIcons_;
    DateTimePicker clockPicker_;
    bool utilitySelectable_=true;
    int utilityActive_=-1;
    std::vector<std::string> utilityValues_;
    std::vector<bool> utilityValueActive_;
    std::vector<int> utilityValueWidths_;
};
