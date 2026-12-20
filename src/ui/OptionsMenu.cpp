#include "ThemeFont.h"
#include "UiStyle.h"
#include "PreviewPng.h"
#include "FileImage.h"
#include "OptionsMenu.h"
#include "QuickOverlayLayout.h"
#include "ControlHints.h"
#include "ListPaging.h"
#include "ScrollBar.h"
#include "i18n/Messages.h"
#include <algorithm>
#include <filesystem>
#include <iostream>

namespace {
constexpr int interfaceRowCount=11;
constexpr const char* labels[] = {
    "OPTIONS", "Resume", "Restart launcher", "Restart device", "Shut down device",
    "RESTART LAUNCHER?", "RESTART DEVICE?", "SHUT DOWN DEVICE?",
    "Cancel", "OK", "A / ENTER: select     B / ESC: back",
    "Please wait...", "Action unavailable", "B / ESC: back",
    "Scrape current system", "Refresh systems", "SCRAPE CURRENT SYSTEM?", "A: cancel     B / ESC: hide",
    "Animations: OFF", "Animations: ON", "Restart", "Quit", "RESTART", "Launcher", "Device", "QUICK MENU", "LANGUAGE", "Only missing games", "Overwrite found games", "SYSTEM OPTIONS", "GAME OPTIONS", "Add to favorites", "Remove from favorites",
    "SETTINGS", "Interface", "Language", "INTERFACE", "Metadata: ON", "Metadata: OFF",
    "Screensaver", "SCREENSAVER", "Off", "1 minute", "3 minutes", "5 minutes",
    "TRANSITIONS", "None", "Slide", "Fade", "Transitions", "UI sounds: OFF", "UI sounds: ON",
    "Notification vibration: OFF", "Notification vibration: ON",
    "Animations", "Metadata", "UI sounds", "Notification vibration", "BIOS WARNING", "Show metadata", "Scrape this game", "Clear metadata", "Clear all metadata", "CLEAR GAME METADATA?", "CLEAR ALL SYSTEM METADATA?", "SCRAPE THIS GAME?", "CLEAR METADATA", "OVERWRITE GAME METADATA?", "Date & Time", "DATE & TIME", "Timezone", "Date format", "Clock format", "TIMEZONE", "AREA", "Display", "DISPLAY", "Brightness", "RetroAchievements", "Game Cover Style", "Recognized extensions", "Advanced options", "Device audio", "Rotate", "Internet connection", "Controllers & hotkeys", "Core Manager", "Native theme", "UI Animations", "Manual", "Manuals & ScreenScraper", "System names", "BIOS source", "High contrast", "Screen effect", "Volume", "Font size", "Navigation hints", "Background gradient", "Swap menu A/B"
};
}

void OptionsMenu::openFirmware(const std::string& message,const std::string& acceptLabel,const std::string& title) {
    open();utilityAcceptLabel_=acceptLabel;utilityTitle_=title;updateScrape(message,false);page_=Page::Firmware;selected_=0;
}

void OptionsMenu::open() { powerConfirmation_=false;standaloneQuestion_=false;utilityAcceptLabel_.clear();languageParent_=Page::Closed; contextual_=false; quick_=false; singleGame_=false;clearing_=false;page_ = Page::Options; selected_ = 0; pending_ = Request::None; }
void OptionsMenu::openSettings(const std::string& language,int selected) {
    if(selected<0)settingsFromQuick_=quick_ && page_==Page::Options;
    open();currentLanguage_=language;
    if(selected<0){page_=Page::SettingsRoot;selected_=0;}
    else {page_=Page::Settings;selected_=std::clamp(selected,0,23);settingsSection_=sectionForSetting(selected_);}
}
void OptionsMenu::openQuick() { open(); quick_=true; settingsFromQuick_=false; }
void OptionsMenu::openUtility(std::string title,std::vector<std::string> rows,bool selectable){
    open();utilityThemePalettes_.clear();themePreview_.clear();pageRepeat_.reset();progressText_.clear();utilityIntro_.clear();utilityIntroLines_=0;utilityHelp_.clear();utilityDescriptions_.clear();utilityHelpEnabled_=utilityCompactHelp_=false;utilityHelpText_.clear();utilityDecorations_.clear();utilityAccents_.clear();utilityProgress_=-1;utilityBody_.clear();utilityIcons_.clear();utilityFullScreen_=utilityImage_=false;utilityPreviewEnabled_=false;utilityPreviewTitle_.clear();utilityPreviewDescription_.clear();page_=Page::Utility;utilityTitle_=std::move(title);utilityRows_=std::move(rows);utilitySelectable_=selectable;utilityActive_=-1;utilityValues_.clear();utilityValueActive_.clear();utilityValueWidths_.clear();
}
void OptionsMenu::openUtilityQuestion(std::string title,std::string question,std::string acceptLabel,int textRows){
    openUtility(std::move(title),{},false);utilityQuestion_=std::move(question);utilityAcceptLabel_=std::move(acceptLabel);
    utilityQuestionRows_=std::clamp(textRows,1,10);standaloneQuestion_=true;page_=Page::UtilityConfirm;selected_=0;
}
void OptionsMenu::openContext(bool system, bool favorite, bool hasMetadata) {
    open(); contextual_=true; systemContext_=system; favoriteContext_=favorite;
    page_=Page::Context;singleGame_=!system;hasGameMetadata_=hasMetadata;
}
void OptionsMenu::openDateTime(bool clock24Hour,DateFormat format,const std::vector<std::string>& zones,const std::string& current) {
    open();page_=Page::DateTime;clock24Hour_=clock24Hour;dateFormat_=format;zones_=zones;timezone_=current;
    regions_.clear();
    for(const auto& zone:zones_)regions_.push_back(zone.substr(0,zone.find('/')));
    std::sort(regions_.begin(),regions_.end());regions_.erase(std::unique(regions_.begin(),regions_.end()),regions_.end());
}
void OptionsMenu::openLanguage(const std::string& language) {
    open(); page_=Page::Language;currentLanguage_=language;
    languageText_.resize(Messages::languages().size());
    for (std::size_t i=0;i<Messages::languages().size();++i)
        if (language==Messages::languages()[i].id) selected_=static_cast<int>(i);
}
std::string OptionsMenu::selectedLanguage() const { return Messages::languages()[selected_].id; }
void OptionsMenu::close() { if (page_ != Page::Stopping) {page_ = Page::Closed;settingsFromQuick_=false;pageRepeat_.reset();} }

void OptionsMenu::openSystemFormats(const std::string& systemName,const std::vector<std::string>& extensions)
{
    std::vector<std::string> rows{systemName};
    if(extensions.empty()) rows.emplace_back(tr("No extensions configured"));
    else rows.insert(rows.end(),extensions.begin(),extensions.end());
    openUtility(tr("RECOGNIZED EXTENSIONS"),std::move(rows),false);
    page_=Page::SystemFormats;
}

void OptionsMenu::pageList(int direction,int width,int height)
{
    if(isTextViewer() && !utilityBody_.empty()){progressText_.scroll(direction,true);return;}
    int count=0,visible=0;
    QuickOverlayLayout layout(width,height);
    if(utilityFullScreen_ && page_==Page::Utility){layout.left=UiStyle::padding;layout.width=width-2*layout.left;layout.titleY=layout.rowHeight;layout.rowTop=2*layout.rowHeight;}
    if(page_==Page::SettingsRoot || page_==Page::Settings)return; // Short grouped menus do not page.
    else if(page_==Page::TimezoneRegion)count=static_cast<int>(regions_.size());
    else if(page_==Page::TimezoneCity)count=static_cast<int>(zoneChoices_.size());
    else if(page_==Page::SystemFormats || (page_==Page::Utility && (utilitySelectable_ || utilityFullScreen_)))count=static_cast<int>(utilityRows_.size());
    else return; // Small pickers, confirmations and controls do not page.
    if(page_==Page::TimezoneRegion || page_==Page::TimezoneCity)visible=layout.visibleRows(height,ControlHints::height,6);
    else visible=layout.visibleRows(height-utilityHelpHeight(),ControlHints::height,utilityVisibleLimit());
    selected_=pagedListIndex(selected_,count,visible,direction);
}

OptionsMenu::Request OptionsMenu::handle(Action action)
{
    if (!isOpen() || page_ == Page::Stopping) return Request::None;
    if(page_==Page::ManualClock){
        if(action==Action::Back)return Request::UtilityBack;
        if(action==Action::Left)selected_=(selected_+4)%5;
        else if(action==Action::Right)selected_=(selected_+1)%5;
        else if(action==Action::Up || action==Action::Down)clockPicker_.adjust(selected_,action==Action::Up?1:-1);
        else if(action==Action::Accept)return Request::ApplyClock;
        return Request::None;
    }
    if(page_==Page::SystemFormats){
        if(action==Action::Back){openContext(true);selected_=2;}
        else if(action==Action::Up || action==Action::Down)
            selected_=std::clamp(selected_+(action==Action::Up?-1:1),0,std::max(0,int(utilityRows_.size())-1));
        return Request::None;
    }
    if(page_==Page::Utility){
        if(action==Action::Back)return Request::UtilityBack;
        if(!utilityBody_.empty()){
            if(action==Action::Up || action==Action::Down)progressText_.scroll(action==Action::Up?-1:1);
            return Request::None;
        }
        if((!utilitySelectable_ && !utilityFullScreen_) || utilityRows_.empty())return Request::None;
        const int count=static_cast<int>(utilityRows_.size());
        if(action==Action::Up)selected_=isTextViewer()?std::max(0,selected_-1):(selected_+count-1)%count;
        else if(action==Action::Down)selected_=isTextViewer()?std::min(count-1,selected_+1):(selected_+1)%count;
        else if(action==Action::Accept)return Request::UtilitySelect;
        return Request::None;
    }
    if(page_==Page::UtilityConfirm){
        if(action==Action::Left)selected_=1;
        else if(action==Action::Right)selected_=0;
        else if(action==Action::Back || (action==Action::Accept && selected_==0)){page_=Page::Utility;selected_=0;if(standaloneQuestion_)return Request::UtilityBack;}
        else if(action==Action::Accept){page_=Page::Utility;selected_=0;return Request::ConfirmUtility;}
        return Request::None;
    }
    if (page_==Page::Firmware) {
        if (action==Action::Left) selected_=1;
        else if (action==Action::Right) selected_=0;
        else if (action==Action::Back || (action==Action::Accept && selected_==0)) close();
        else if (action==Action::Accept) { close();return Request::ContinueLaunch; }
        return Request::None;
    }
    if(page_==Page::SettingsRoot){
        if(action==Action::Back){if(settingsFromQuick_)openQuick();else close();}
        else if(action==Action::Up || action==Action::Down)selected_=(selected_+(action==Action::Up?3:1))%4;
        else if(action==Action::Accept){settingsSection_=selected_;page_=Page::Settings;selected_=settingsSections[settingsSection_].front();if(settingsSection_==3)return Request::OpenAudio;}
        return Request::None;
    }
    if(page_==Page::Power){
        if(action==Action::Back){page_=Page::Settings;settingsSection_=2;selected_=13;}
        else if(action==Action::Up || action==Action::Down)selected_=1-selected_;
        else if(action==Action::Accept){pending_=selected_==0?Request::Reboot:Request::PowerOff;powerConfirmation_=true;page_=Page::Confirm;selected_=0;}
        return Request::None;
    }
    if (page_==Page::Confirm) {
        // OK is on the left, Cancel on the right. Entry always selects Cancel.
        if (action==Action::Left) selected_=1;
        else if (action==Action::Right) selected_=0;
        else if (action==Action::Back || (action==Action::Accept && selected_==0)) {
            page_=powerConfirmation_?Page::Power:(pending_==Request::ClearGameMetadata || pending_==Request::ClearSystemMetadata || (pending_==Request::Scrape && singleGame_))?Page::Context:
                quick_ && (pending_==Request::RestartLauncher || pending_==Request::Reboot)?Page::Restart:Page::Options;
            selected_=0;
        } else if (action==Action::Accept) {
            page_=Page::Stopping;
            return pending_;
        }
        return Request::None;
    }
    if(page_==Page::Display) {
        const bool available=brightness_>=0;const int count=available?2:1;
        if(action==Action::Back){page_=Page::Settings;selected_=2;}
        else if(action==Action::Up || action==Action::Down)selected_=(selected_+(action==Action::Up?count-1:1))%count;
        else if(available && selected_==0 && (action==Action::Left || action==Action::Right))
            return action==Action::Left?Request::BrightnessDown:Request::BrightnessUp;
        else if(action==Action::Accept && selected_==(available?1:0)) {
            page_=Page::DisplaySleep;selected_=0;
            for(std::size_t i=0;i<displaySleepMinutes.size();++i)if(displaySleepMinutes[i]==sleepMinutes_)selected_=int(i);
        }
        return Request::None;
    }
    if(page_==Page::DateTime){
        const bool timezone=!zones_.empty();const int count=timezone?4:3;
        if(action==Action::Back){page_=Page::Settings;selected_=5;}
        else if(action==Action::Up || action==Action::Down)selected_=(selected_+(action==Action::Up?count-1:1))%count;
        else if(action==Action::Accept){
            if(timezone && selected_==0){
                page_=Page::TimezoneRegion;
                const auto area=timezone_.substr(0,timezone_.find('/'));
                const auto found=std::find(regions_.begin(),regions_.end(),area);selected_=found==regions_.end()?0:int(found-regions_.begin());
            }else if(selected_==count-1)return Request::OpenClock;
            else return selected_==(timezone?1:0)?Request::CycleDateFormat:Request::ToggleClockFormat;
        }
        return Request::None;
    }
    if(page_==Page::TimezoneRegion || page_==Page::TimezoneCity){
        const bool area=page_==Page::TimezoneRegion;const auto& choices=area?regions_:zoneChoices_;
        const int count=static_cast<int>(choices.size());
        if(action==Action::Back){
            if(area){page_=Page::DateTime;selected_=0;}
            else{page_=Page::TimezoneRegion;const auto found=std::find(regions_.begin(),regions_.end(),region_);selected_=found==regions_.end()?0:int(found-regions_.begin());}
        }else if(count && (action==Action::Up || action==Action::Down))selected_=(selected_+(action==Action::Up?count-1:1))%count;
        else if(count && action==Action::Accept){
            const auto chosen=choices[selected_];
            if(area && chosen.find('/')==std::string::npos && std::find(zones_.begin(),zones_.end(),chosen)==zones_.end()){
                region_=chosen;zoneChoices_.clear();
                for(const auto& zone:zones_)if(zone.rfind(region_+"/",0)==0)zoneChoices_.push_back(zone);
                page_=Page::TimezoneCity;const auto found=std::find(zoneChoices_.begin(),zoneChoices_.end(),timezone_);
                selected_=found==zoneChoices_.end()?0:int(found-zoneChoices_.begin());
            }else{pendingTimezone_=chosen;page_=Page::DateTime;selected_=0;return Request::SetTimezone;}
        }
        return Request::None;
    }
    if (page_==Page::Language) {
        if (action==Action::Back) { if (languageParent_==Page::Settings) { page_=Page::Settings;selected_=1; } else close(); }
        else if (action==Action::Up || action==Action::Down) selected_=(selected_+(action==Action::Up?Messages::languages().size()-1:1))%Messages::languages().size();
        else if (action==Action::Accept) return Request::ChangeLanguage;
        return Request::None;
    }
    if (page_==Page::Settings || page_==Page::Interface) {
        if (action==Action::Back) {
            if (page_==Page::Interface) { page_=Page::Settings;settingsSection_=0;selected_=0; } else {page_=Page::SettingsRoot;selected_=settingsSection_;}
        } else if (action==Action::Up || action==Action::Down) {
            if(page_==Page::Settings){
                const auto& entries=settingsSections[settingsSection_];
                const auto position=std::find(entries.begin(),entries.end(),selected_)-entries.begin();
                selected_=entries[(position+(action==Action::Up?entries.size()-1:1))%entries.size()];
            }else selected_=(selected_+(action==Action::Up?interfaceRowCount-1:1))%interfaceRowCount;
        }
        else if (action==Action::Accept) {
            if (page_==Page::Settings) {
                if(selected_==13){page_=Page::Power;selected_=0;return Request::None;}
                if(selected_==12)return Request::OpenBiosSource;
                if(selected_==11)return Request::OpenManuals;
                if(selected_==10)return Request::OpenCoreUpdates;
                if(selected_==9)return Request::OpenControls;
                if(selected_==8)return Request::OpenNetwork;
                if(selected_==14)return Request::OpenFrontendSettings;
                if(selected_==7)return Request::ToggleDeviceAudio;
                if(selected_==15)return Request::OpenDeviceVolume;
                if(selected_==16)return Request::OpenFontSize;
                if(selected_==17)return Request::ToggleBackgroundMusic;
                if(selected_==18)return Request::OpenMusicVolume;
                if(selected_==23)return Request::OpenEffectsVolume;
                if(selected_==19)return Request::OpenThemeTracks;
                if(selected_==22)return Request::OpenTabVisibility;
                if(selected_==21)return Request::OpenNativeTheme;
                if(selected_==20)return Request::ToggleMusicPriority;
                if(selected_==6)return Request::OpenAchievementsSettings;
                if (selected_==5) return Request::OpenDateTime;
                if (selected_==0) { page_=Page::Interface;selected_=0; }
                else if (selected_==1) { openLanguage(currentLanguage_);languageParent_=Page::Settings; }
                else if (selected_==2) {
                    page_=Page::Display;selected_=0;
                } else return selected_==3?Request::ToggleUiSounds:Request::ToggleVibration;
            } else if (selected_==0) return Request::ToggleAnimations;
            else if (selected_==1) return Request::ToggleMetadata;
            else if (selected_==2) { page_=Page::Transitions;selected_=static_cast<int>(transition_); }
            else if(selected_==3)return Request::ToggleCoverStyle;
            else if(selected_==4)return Request::OpenScreenEffect;
            else if(selected_==5)return Request::ToggleUiAnimations;
            else if(selected_==6)return Request::ToggleSystemNames;
            else if(selected_==7)return Request::ToggleHighContrast;
            else if(selected_==8)return Request::ToggleNavigationHints;
            else if(selected_==9)return Request::ToggleBackgroundGradient;
            else return Request::ToggleMenuAB;
        }
        return Request::None;
    }
    if (page_==Page::Transitions || page_==Page::DisplaySleep) {
        const bool transition=page_==Page::Transitions;
        const int count=transition?static_cast<int>(systemTransitionNames.size()):4;
        if (action==Action::Back) { page_=transition?Page::Interface:Page::Display;selected_=transition?2:(brightness_>=0?1:0); }
        else if (action==Action::Up || action==Action::Down) selected_=(selected_+(action==Action::Up?count-1:1))%count;
        else if (action==Action::Accept) {
            if (transition) pendingTransition_=static_cast<SystemTransition>(selected_);
            else pendingSleepMinutes_=displaySleepMinutes[selected_];
            page_=transition?Page::Interface:Page::Display;selected_=transition?2:(brightness_>=0?1:0);
            return transition?Request::SetTransition:Request::SetDisplaySleep;
        }
        return Request::None;
    }
    if (page_ == Page::Scraping || page_ == Page::Result) {
        if (action == Action::Back) close();
        else if (action == Action::Accept && page_ == Page::Scraping) return Request::CancelScrape;
        else if (action == Action::Accept) close();
        return Request::None;
    }
    if (page_==Page::Context) {
        if (action==Action::Back) close();
        else if(action==Action::Up || action==Action::Down){const int count=systemContext_?5:8;selected_=(selected_+(action==Action::Up?count-1:1))%count;}
        else if (action==Action::Accept) {
            if ((systemContext_ && selected_==0) || (!systemContext_ && selected_==2)) { pending_=Request::Scrape;page_=singleGame_?Page::Confirm:Page::ScrapeMode;overwriteScraped_=singleGame_;selected_=0; }
            else if(selected_==(systemContext_?4:7))return Request::ToggleScrapeProvider;
            else if(systemContext_ && selected_==2) return Request::ShowSystemFormats;
            else if(selected_==(systemContext_?3:5))return Request::ShowCoreSelection;
            else if(!systemContext_ && selected_==6)return Request::ShowManual;
            else if(!systemContext_ && selected_==3)return Request::FindScrapeTitle;
            else if(!systemContext_ && selected_==0) {close();return Request::ToggleFavorite;}
            else if(!systemContext_ && selected_==1) {close();return Request::ShowMetadata;}
            else {pending_=systemContext_?Request::ClearSystemMetadata:Request::ClearGameMetadata;page_=Page::Confirm;selected_=0;}
        }
        return Request::None;
    }
    if (page_==Page::ScrapeMode) {
        if (action==Action::Back || (action==Action::Accept && selected_==0)) {
            page_=contextual_?Page::Context:Page::Options; selected_=0;
        } else if (action==Action::Up || action==Action::Down) {
            selected_=(selected_+(action==Action::Up?2:1))%3;
        } else if (action==Action::Accept) {
            overwriteScraped_=selected_==2;
            page_=Page::Stopping;
            return Request::Scrape;
        }
        return Request::None;
    }
    if (quick_) {
        const auto parent=[&] {
            const bool restart=page_==Page::Restart;
            page_=Page::Options;
            selected_=restart?1:0;
        };
        if (action==Action::Back) {
            if (page_==Page::Options) close(); else parent();
        } else if (page_==Page::Error) {
            if (action==Action::Accept) parent();
        } else if (action==Action::Up || action==Action::Down) {
            const int rows=page_==Page::Options?3:2;
            selected_=(selected_+(action==Action::Up?rows-1:1))%rows;
        } else if (action==Action::Accept) {
            if (page_==Page::Options) {
                if (selected_==0)return Request::OpenSettings;
                if (selected_==1) page_=Page::Restart;
                else { pending_=Request::PowerOff; page_=Page::Confirm; }
                selected_=0;
            } else if (page_==Page::Restart) {
                pending_=selected_==0?Request::RestartLauncher:Request::Reboot;
                page_=Page::Confirm; selected_=0;
            }
        }
        return Request::None;
    }
    if (action == Action::Back) {
        if (page_ == Page::Options) close();
        else { page_ = Page::Options; selected_ = 0; }
    } else if (page_ == Page::Error) {
        if (action == Action::Accept) { page_ = Page::Options; selected_ = 0; }
    } else if (action == Action::Up || action == Action::Down) {
        const int rows = page_ == Page::Options ? 7 : 2;
        selected_ = (selected_ + (action == Action::Up ? rows-1 : 1)) % rows;
    } else if (action == Action::Accept) {
        if (selected_ == 0) {
            if (page_ == Page::Options) close();
            else { page_ = Page::Options; selected_ = 0; }
        } else if (page_ == Page::Options) {
            if (selected_ == 6) return Request::ToggleAnimations;
            if (selected_ == 5) { close(); return Request::Refresh; }
            pending_ = static_cast<Request>(selected_);
            page_ = pending_==Request::Scrape ? Page::ScrapeMode : Page::Confirm;
            selected_ = 0; // Cancel is always selected when entering confirmation.
        }
    }
    return Request::None;
}

void OptionsMenu::showScrape(const std::string& message,bool clearing,bool screenScraper)
{
    clearing_=clearing;
    activeScreenScraper_=screenScraper;
    page_ = Page::Scraping;
    updateScrape(message,true);
}

void OptionsMenu::updateScrape(const std::string& message, bool running)
{
    if (message != progress_) {
        progress_ = message;
        SDL_DestroyTexture(utilityPreview_);utilityPreview_=nullptr;utilityPreviewAttempted_=false;previewCaption_.clear();previewFrame_.clear();
    progressText_.clear();
    }
    if (page_ == Page::Scraping || page_ == Page::Result) page_ = running ? Page::Scraping : Page::Result;
}

void OptionsMenu::text(SDL_Renderer* renderer, int label, int x, int y, int maxWidth, TextAlign align, int maxHeight)
{
    if(label>=0 && label<int(textures_.size()))textures_[label].draw(renderer,headingFont_?headingFont_:font_,tr(labels[label]),x,y,255,maxWidth,maxHeight,align,colors_.text);
}

void OptionsMenu::textInk(SDL_Renderer* renderer, int label, int x, int y, int maxWidth, TextAlign align, int maxHeight, SDL_Color ink)
{
    static_assert(std::size(labels)==std::tuple_size<decltype(textures_)>::value,"Menu labels and text cache must stay in sync");
    if(label<0 || label>=int(textures_.size()) || label>=int(std::size(labels)))return;
    textures_[label].draw(renderer,font_,tr(labels[label]),x,y,255,maxWidth,maxHeight,align,ink);
}

void OptionsMenu::render(SDL_Renderer* renderer, int width, int height)
{
    viewportWidth_=width;viewportHeight_=height;
    if (!fontAttempted_) {
        fontAttempted_ = true;
        for(const char* path:themeFontCandidates({
                "/System/Library/Fonts/Supplemental/Arial.ttf",
                "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
                "/usr/share/fonts/TTF/DejaVuSans.ttf",
                "/usr/share/fonts/liberation/LiberationSans-Regular.ttf"})) {
            if (std::filesystem::exists(path)) font_ = TTF_OpenFont(path, QuickOverlayLayout::fontSize);
            if (font_) {previewFont_=TTF_OpenFont(path,UiStyle::secondary);headingFont_=TTF_OpenFont(path,UiStyle::heading);break;}
        }
        if (!font_) std::cerr << "Cannot load options menu font: " << TTF_GetError() << std::endl;
    }
    if(page_==Page::Confirm || page_==Page::UtilityConfirm || page_==Page::Firmware){
        const std::string_view primary=(page_==Page::UtilityConfirm || page_==Page::Firmware) && !utilityAcceptLabel_.empty()?std::string_view(utilityAcceptLabel_):std::string_view(tr("OK"));
        const std::string_view cancel=tr("Cancel");
        if(primary!=std::string_view(confirmationPrimary_) || cancel!=std::string_view(confirmationCancel_) || !confirmationTextWidth_){
            confirmationPrimary_=primary;confirmationCancel_=cancel;int first=0,second=0;
            if(font_){TTF_SizeUTF8(font_,primary.data(),&first,nullptr);TTF_SizeUTF8(font_,cancel.data(),&second,nullptr);}
            confirmationTextWidth_=std::max(first,second);
        }
    }
    QuickOverlayLayout layout(width,height);
    if(utilityFullScreen_ && page_==Page::Utility){layout.left=UiStyle::padding;layout.width=width-2*layout.left;layout.titleY=layout.rowHeight;layout.rowTop=2*layout.rowHeight;}
    const int introTop=layout.rowTop;
    const int introHeight=page_==Page::Utility && !utilityIntro_.empty()
        ? utilityIntroLines_*(font_?TTF_FontLineSkip(font_):UiStyle::menu) : 0;
    if(introHeight)layout.rowTop+=introHeight+UiStyle::padding/2;
    const int panelWidth=layout.width;
    const int rows = page_==Page::Display?(brightness_>=0?2:1) : page_==Page::SettingsRoot?4 : page_==Page::Settings?static_cast<int>(settingsSections[settingsSection_].size()) : page_==Page::Interface?interfaceRowCount : page_==Page::Transitions?static_cast<int>(systemTransitionNames.size()) : page_==Page::DisplaySleep?4 : page_==Page::Context ? (systemContext_?5:8) : page_==Page::Language ? static_cast<int>(Messages::languages().size()) : page_==Page::ScrapeMode ? 3 : page_ == Page::Options ? (quick_ ? 3 : 7) : 2;
    const int helpHeight=utilityHelpHeight();
    const int panelRows=page_==Page::Utility || page_==Page::SystemFormats?
        std::min(layout.visibleRows(height-helpHeight,ControlHints::height,utilityVisibleLimit()),int(utilityRows_.size())):
        page_==Page::TimezoneRegion || page_==Page::TimezoneCity?6:page_==Page::DateTime || page_==Page::ManualClock?4:rows;
    auto panel=layout.panel(panelRows,height,ControlHints::height);
    if(helpHeight)panel.h=std::max(1,std::min(layout.row(panelRows).y+helpHeight+UiStyle::padding/2,
        height-ControlHints::height-8)-panel.y);
    if(page_==Page::Firmware || page_==Page::Scraping || page_==Page::Result)
        panel.h=std::max(1,height-ControlHints::height-8-panel.y);
    if(page_==Page::Stopping || page_==Page::Error)
        panel={layout.left-UiStyle::padding,height/2-layout.rowHeight,layout.width+2*UiStyle::padding,2*layout.rowHeight};
    if(page_==Page::Utility && !utilityBody_.empty())panel.h=std::max(1,height-ControlHints::height-8-panel.y);
    if(page_==Page::Utility && utilityPreviewEnabled_)panel.h=std::max(panel.h,height*3/4-panel.y);
    if(page_==Page::Utility && !utilityPreviewTitle_.empty())panel.h=std::max(1,height-ControlHints::height-12-panel.y);
    const int questionHeight=std::min((font_?TTF_FontLineSkip(font_):UiStyle::menu)*utilityQuestionRows_,std::max(1,height-ControlHints::height-8-layout.rowTop-layout.rowHeight-2*UiStyle::padding));
    if(page_==Page::UtilityConfirm && standaloneQuestion_)panel.h=std::max(1,std::min(height-ControlHints::height-8-panel.y,layout.rowTop+questionHeight+layout.rowHeight+2*UiStyle::padding-panel.y));
    if(utilityFullScreen_ && page_==Page::Utility)panel={0,0,width,height-ControlHints::height};
    if(utilityFullScreen_ && page_==Page::UtilityConfirm){UiStyle::color(renderer,colors_.panel);SDL_Rect backdrop{0,0,width,height-ControlHints::height};SDL_RenderFillRect(renderer,&backdrop);}
    UiStyle::dialog(renderer,panel,colors_);
    const auto listGutter=[&](int total,int visible,int first,int listWidth){
        if(total<=visible)return 0;
        const int bar=ScrollBar::thickness(width);
        ScrollBar::draw(renderer,{layout.left+listWidth-bar,layout.rowTop,bar,std::max(1,visible*(layout.rowHeight+UiStyle::rowGap)-UiStyle::rowGap)},total,visible,first,colors_);
        return bar+ScrollBar::gap;
    };
    if (page_ == Page::Scraping || page_ == Page::Result) {
        if(clearing_)text(renderer,66,width/2,height/4,panelWidth-24);
        else {
            const auto title=std::string(tr("Scrape"))+" · "+(activeScreenScraper_?"ScreenScraper":"Libretro");
            utilityTitleText_.draw(renderer,headingFont_?headingFont_:font_,title,width/2,height/4,255,panelWidth-24);
        }
        progressText_.draw(renderer,font_,progress_,{layout.left+12,height/3,panelWidth-24,height/3},colors_.text,SDL_GetTicks(),colors_);

        return;
    }
    if (page_ == Page::Stopping || page_ == Page::Error) {
        text(renderer, page_ == Page::Stopping ? 11 : 12, width/2, height/2, panelWidth-24);

        return;
    }
    if (page_==Page::Firmware) {
        if(utilityTitle_.empty())text(renderer,58,width/2,layout.titleY,panelWidth-24);else utilityTitleText_.draw(renderer,headingFont_?headingFont_:font_,utilityTitle_,width/2,layout.titleY,255,panelWidth-24);
        progressText_.draw(renderer,font_,progress_,{layout.left+12,layout.rowTop,panelWidth-24,std::max(1,panel.y+panel.h-2*UiStyle::padding-layout.rowHeight-layout.rowTop)},colors_.text,SDL_GetTicks(),colors_);
        for (int side=0;side<2;++side) {
            auto button=layout.confirmationButton(side,confirmationTextWidth_);button.y=panel.y+panel.h-UiStyle::padding-layout.rowHeight;
            const bool selected=selected_==(side==0?1:0);
            // Il pulsante selezionato e' riempito col colore del testo e scrive
            // col colore di sfondo: contrasto massimo su temi chiari e scuri.
            const auto fill=selected?colors_.text:colors_.background;
            const auto ink=selected?colors_.background:colors_.text;
            UiStyle::roundedRect(renderer,button,fill,&colors_.text);
            if(side==0 && !utilityAcceptLabel_.empty())utilityAcceptText_.draw(renderer,font_,utilityAcceptLabel_,button.x+button.w/2,button.y+button.h/2,255,button.w-12,0,TextAlign::Center,ink);
            else textInk(renderer,side==0?9:8,button.x+button.w/2,button.y+button.h/2,button.w-12,TextAlign::Center,0,ink);
        }
        return;
    }
    if(page_==Page::TimezoneRegion || page_==Page::TimezoneCity){
        text(renderer,page_==Page::TimezoneRegion?74:73,width/2,layout.titleY,panelWidth-24);
        const auto& choices=page_==Page::TimezoneRegion?regions_:zoneChoices_;
        const int visible=layout.visibleRows(height,ControlHints::height,6);
        const int first=std::max(0,selected_-visible+1);
        const int gutter=listGutter(static_cast<int>(choices.size()),visible,first,layout.width);
        for(int row=0;row<visible && first+row<int(choices.size());++row){
            auto rect=layout.row(row);rect.w-=gutter;const bool selected=first+row==selected_;
            const auto& choice=choices[first+row];
            const bool active=page_==Page::TimezoneCity && choice==timezone_;
            drawMenuItem(renderer,rect,{selected,active,true},colors_);
            const auto label=page_==Page::TimezoneCity?choice.substr(region_.size()+1):choice;
            zoneText_[row].draw(renderer,font_,label,rect.x+12,rect.y+rect.h/2,255,rect.w-24-activeIndicatorWidth(rect),rect.h-4,TextAlign::Left,
                selected?UiStyle::selectionInk(colors_):colors_.text);
        }
        return;
    }
    if(page_==Page::DateTime){
        text(renderer,69,width/2,layout.titleY,panelWidth-24);
        const bool timezone=!zones_.empty();const int count=timezone?4:3;
        for(int row=0;row<count;++row){
            const auto rect=layout.row(row);const bool selected=row==selected_;
            drawMenuItem(renderer,rect,{selected,false,true},colors_);
            if(row==count-1){zoneText_[row].draw(renderer,font_,tr("Device clock"),rect.x+12,rect.y+rect.h/2,255,rect.w-24,rect.h-4,TextAlign::Left,colors_.text);continue;}
            const bool zone=timezone && row==0,date=row==(timezone?1:0);
            const char* value=zone?timezone_.c_str():date?dateFormatLabels[static_cast<unsigned>(dateFormat_)]:tr(clock24Hour_?"24-hour":"12-hour");
            const int valueWidth=rect.w*52/100;
            text(renderer,zone?70:date?71:72,rect.x+12,rect.y+rect.h/2,std::max(1,rect.w-valueWidth-36),TextAlign::Left,rect.h-4);
            values_[row].draw(renderer,font_,value,rect.x+rect.w-12,rect.y+rect.h/2,255,valueWidth,rect.h-4,TextAlign::Right,colors_.active);
        }
        return;
    }
    if(page_==Page::ManualClock){
        values_[6].draw(renderer,headingFont_?headingFont_:font_,tr("SET DATE AND TIME"),width/2,layout.titleY,255,panelWidth-24);
        const char* labels[]={"Day","Month","Year","Hour","Minute"};
        const int gap=UiStyle::padding/2,cell=std::max(1,(layout.width-4*gap)/5);
        for(int i=0;i<5;++i){
            const int x=layout.left+i*(cell+gap),center=x+cell/2;
            zoneText_[i].draw(renderer,font_,tr(labels[i]),center,layout.rowTop+layout.rowHeight/2,255,cell,layout.rowHeight-4,TextAlign::Center,colors_.label);
            SDL_Rect value{x,layout.rowTop+2*layout.rowHeight,cell,layout.rowHeight};
            drawMenuItem(renderer,value,{i==selected_,false,true},colors_);
            values_[i].draw(renderer,font_,clockPicker_.field(i),center,value.y+value.h/2,255,cell-8,value.h-4,TextAlign::Center,colors_.text);
            const int arrow=std::max(3,layout.rowHeight/6);
            UiStyle::color(renderer,i==selected_?colors_.focus:colors_.label);
            const SDL_Point up[]={{center-arrow,value.y-arrow},{center,value.y-2*arrow},{center+arrow,value.y-arrow}};
            const SDL_Point down[]={{center-arrow,value.y+value.h+arrow},{center,value.y+value.h+2*arrow},{center+arrow,value.y+value.h+arrow}};
            SDL_RenderDrawLines(renderer,up,3);SDL_RenderDrawLines(renderer,down,3);
        }
        return;
    }
    if(page_==Page::Utility || page_==Page::SystemFormats){
        utilityTitleText_.draw(renderer,headingFont_?headingFont_:font_,utilityTitle_,width/2,layout.titleY,255,panelWidth-24);
        if(introHeight)progressText_.draw(renderer,font_,utilityIntro_,
            {layout.left+8,introTop,panelWidth-16,introHeight},colors_.text,SDL_GetTicks(),colors_);
        if(!utilityBody_.empty()){
            progressText_.draw(renderer,font_,utilityBody_,{layout.left+12,layout.rowTop,panelWidth-24,std::max(1,panel.y+panel.h-layout.rowTop-UiStyle::padding-(utilityProgress_>=0?14:0))},colors_.text,SDL_GetTicks(),colors_,true);
            if(utilityProgress_>=0)
                UiStyle::progress(renderer,{layout.left+12,panel.y+panel.h-UiStyle::padding-5,panelWidth-24,5},
                                  int(std::lround(utilityProgress_*100)),colors_);
            return;
        }
        if(utilityImage_){
            if(!utilityPreviewAttempted_){utilityPreviewAttempted_=true;
                if(auto* image=readFileImage(utilityPreviewPath_)){utilityPreview_=SDL_CreateTextureFromSurface(renderer,image);SDL_FreeSurface(image);}}
            SDL_Rect area{layout.left,layout.rowTop,layout.width,std::max(1,height-ControlHints::height-layout.rowTop-UiStyle::padding)};
            if(utilityPreview_){
                int w=0,h=0;SDL_QueryTexture(utilityPreview_,nullptr,nullptr,&w,&h);
                auto destination=fittedArtworkRect(area,w,h);
                if(!utilityImageFit_){w=std::max(1,int(w*utilityImageScale_));h=std::max(1,int(h*utilityImageScale_));imagePan_.x=std::clamp(imagePan_.x,std::min(0,(area.w-w)/2),std::max(0,(w-area.w)/2));imagePan_.y=std::clamp(imagePan_.y,std::min(0,(area.h-h)/2),std::max(0,(h-area.h)/2));destination={area.x+(area.w-w)/2-imagePan_.x,area.y+(area.h-h)/2-imagePan_.y,w,h};}
                SDL_Rect old;const bool clipped=SDL_RenderIsClipEnabled(renderer);SDL_RenderGetClipRect(renderer,&old);SDL_RenderSetClipRect(renderer,&area);SDL_RenderCopy(renderer,utilityPreview_,nullptr,&destination);SDL_RenderSetClipRect(renderer,clipped?&old:nullptr);
            }else previewCaption_.draw(renderer,font_,tr("Image unavailable or too large"),width/2,area.y+area.h/2,255,area.w);
            return;
        }
        const int count=static_cast<int>(utilityRows_.size());
        const int visible=std::min(count,layout.visibleRows(height-helpHeight,ControlHints::height,utilityVisibleLimit()));
        const int first=std::clamp(selected_-visible/2,0,std::max(0,count-visible));
        const int listWidth=utilityPreviewEnabled_?layout.width*44/100:layout.width;
        const int gutter=listGutter(count,visible,first,listWidth);
        const int drawn=helpHeight?std::min(count-first,
            std::max(visible,layout.visibleRows(height,ControlHints::height,utilityFullScreen_?32:6))):visible;
        for(int row=0;row<drawn;++row){auto rect=layout.row(row);rect.w=listWidth-gutter;const int index=first+row;
            const auto decoration=index<int(utilityDecorations_.size())?utilityDecorations_[index]:UtilityRowDecoration{};
            if(decoration.section){
                zoneText_[row].draw(renderer,font_,utilityRows_[index],rect.x+12,rect.y+rect.h/2,255,rect.w-24,rect.h-4,TextAlign::Left,colors_.heading);
                UiStyle::color(renderer,colors_.separator);SDL_RenderDrawLine(renderer,rect.x+12,rect.y+rect.h-2,rect.x+rect.w-12,rect.y+rect.h-2);continue;
            }
            const bool selected=utilitySelectable_ && index==selected_;
            drawMenuItem(renderer,rect,{selected,index==utilityActive_,true},colors_);
            const bool value=index<int(utilityValues_.size()) && !utilityValues_[index].empty();
            if(value && utilityValueWidths_[index]<0){int measured=0;if(TTF_SizeUTF8(font_,utilityValues_[index].c_str(),&measured,nullptr)!=0)measured=rect.w*40/100;utilityValueWidths_[index]=measured+12;}
            const int valueWidth=value?std::min(rect.w*40/100,utilityValueWidths_[index]):0;
            const int iconWidth=index<int(utilityIcons_.size())?rect.h:0;
            if(iconWidth)drawFileRowIcon(renderer,{rect.x+8,rect.y,iconWidth,rect.h},utilityIcons_[index],colors_);
            const int contentWidth=rect.w-24-valueWidth-iconWidth-(utilityActive_>=0?activeIndicatorWidth(rect)+6:0);
            const bool accented=index<int(utilityAccents_.size()) && !utilityAccents_[index].empty();
            const int labelWidth=accented?contentWidth*40/100:contentWidth;
            // Come le altre liste: sulla riga selezionata l'inchiostro deve
            // contrastare col riempimento d'accento (verde su verde in Pip-Boy).
            const auto utilityInk=selected?UiStyle::selectionInk(colors_):colors_.text;
            zoneText_[row].draw(renderer,font_,utilityRows_[index],rect.x+12+iconWidth,rect.y+rect.h/2-(decoration.percent>=0?3:0),255,labelWidth,rect.h-4,TextAlign::Left,utilityInk);
            if(accented)accentText_[row].draw(renderer,font_,utilityAccents_[index],rect.x+20+iconWidth+labelWidth,rect.y+rect.h/2,255,std::max(1,contentWidth-labelWidth-8),rect.h-4,TextAlign::Left,colors_.active);
            if(value)values_[row].draw(renderer,font_,utilityValues_[index],rect.x+rect.w-12,rect.y+rect.h/2-(decoration.percent>=0?3:0),255,valueWidth-8,rect.h-4,TextAlign::Right,
                selected?utilityInk:decoration.tone==UtilityRowDecoration::Tone::Warning?colors_.focus:
                decoration.tone==UtilityRowDecoration::Tone::Positive || (index<int(utilityValueActive_.size()) && utilityValueActive_[index])?colors_.active:colors_.label);
            if(decoration.percent>=0)UiStyle::progress(renderer,{rect.x+12,rect.y+rect.h-5,rect.w-24,3},decoration.percent,colors_,decoration.tone==UtilityRowDecoration::Tone::Warning);
        }
        if(helpHeight){
            const auto& text=!utilityHelp_.empty()?utilityHelp_:selected_>=0 && selected_<static_cast<int>(utilityDescriptions_.size())?utilityDescriptions_[selected_]:utilityHelp_;
            const int top=layout.row(visible).y;
            const SDL_Rect card{layout.left,top,layout.width,std::clamp(panel.y+panel.h-UiStyle::padding/2-top,0,helpHeight)};
            // Cover the continuation only when there is help. Rows beyond the
            // unobstructed viewport remain a visual cue under the card.
            if(!text.empty())utilityHelpText_.draw(renderer,previewFont_?previewFont_:font_,text,
                UiStyle::detailCard(renderer,card,colors_),colors_.text,SDL_GetTicks(),colors_);
        }
        if(utilityPreviewEnabled_){
            if(utilityPreviewVisible_ && !utilityPreviewAttempted_){
                utilityPreviewAttempted_=true;
                if(!utilityPreviewPath_.empty())if(auto* image=readPreviewPng(utilityPreviewPath_)){
                    utilityPreview_=SDL_CreateTextureFromSurface(renderer,image);SDL_FreeSurface(image);
                }
            }
            SDL_Rect area{layout.left+layout.width/2,layout.rowTop,layout.width/2-8,std::max(1,panel.y+panel.h-layout.rowTop-48)};
            if(selected_>=0 && selected_<int(utilityThemePalettes_.size())){
                area.h=std::max(1,panel.y+panel.h-layout.rowTop-12);
                themePreview_.draw(renderer,previewFont_?previewFont_:font_,area,utilityThemePalettes_[selected_]);
            }else if(!utilityPreviewTitle_.empty()){
                auto* detailFont=previewFont_?previewFont_:font_;
                const int gap=UiStyle::padding/2,titleHeight=font_?TTF_FontHeight(font_):UiStyle::menu;
                const int line=detailFont?TTF_FontLineSkip(detailFont):UiStyle::secondary;
                const int bottom=panel.y+panel.h-UiStyle::padding;
                previewTitle_.draw(renderer,font_,utilityPreviewTitle_,area.x,area.y+titleHeight/2,255,area.w,0,TextAlign::Left,colors_.text);
                area.y+=titleHeight+gap;
                const int descriptionHeight=utilityPreviewDescription_.empty()?0:std::min(line*5,std::max(line*2,(bottom-area.y)*2/5));
                area.h=std::max(1,bottom-area.y-descriptionHeight-line-3*gap);
                if(utilityPreviewVisible_)previewFrame_.draw(renderer,utilityPreview_,area,font_,{1,1});
                const int statusY=area.y+area.h+gap;
                previewCaption_.draw(renderer,detailFont,utilityPreviewCaption_,area.x,statusY+line/2,255,area.w,0,TextAlign::Left,colors_.label);
                const SDL_Rect description{area.x,statusY+line+gap,area.w,std::max(1,bottom-statusY-line-gap)};
                if(!utilityPreviewDescription_.empty())previewDescription_.draw(renderer,detailFont,utilityPreviewDescription_,
                    UiStyle::detailCard(renderer,description,colors_),colors_.text,SDL_GetTicks(),colors_);
            }else{
                if(utilityPreviewVisible_)previewFrame_.draw(renderer,utilityPreview_,area,font_,{4,3});
                previewCaption_.draw(renderer,font_,utilityPreviewCaption_,area.x+area.w/2,panel.y+panel.h-22,255,area.w,0,TextAlign::Center,colors_.label);
            }
        }
        return;
    }
    if (page_==Page::Confirm || page_==Page::UtilityConfirm) {
        if(page_==Page::UtilityConfirm){
            values_[6].draw(renderer,headingFont_?headingFont_:font_,standaloneQuestion_?utilityTitle_:utilityQuestion_,width/2,layout.titleY,255,panelWidth-24);
            if(standaloneQuestion_)progressText_.draw(renderer,font_,utilityQuestion_,{layout.left+12,layout.rowTop,panelWidth-24,questionHeight},colors_.text,SDL_GetTicks(),colors_);
        }
        else if(pending_==Request::Scrape && singleGame_) {
            const auto title=std::string(tr(labels[hasGameMetadata_?67:65]))+" · "+(screenScraperCovers_?"ScreenScraper":"Libretro");
            utilityTitleText_.draw(renderer,headingFont_?headingFont_:font_,title,width/2,layout.titleY,255,panelWidth-24);
        }
        else text(renderer,pending_==Request::ClearGameMetadata?63:pending_==Request::ClearSystemMetadata?64:4+static_cast<int>(pending_),width/2,layout.titleY,panelWidth-24);
        for (int side=0;side<2;++side) {
            const bool selected=selected_==(side==0?1:0);
            SDL_Rect button=layout.confirmationButton(side,confirmationTextWidth_);
            if(page_==Page::UtilityConfirm && standaloneQuestion_)button.y+=questionHeight+UiStyle::padding;
            // Come sopra: selezionato = riempito col colore del testo, scritta in
            // colore di sfondo. Vale per Si/No, riavvio e spegnimento.
            const auto buttonInk=selected?colors_.background:colors_.text;
            UiStyle::roundedRect(renderer,button,selected?colors_.text:colors_.background,&colors_.text);
            if(page_==Page::UtilityConfirm && side==0 && !utilityAcceptLabel_.empty())utilityAcceptText_.draw(renderer,font_,utilityAcceptLabel_,button.x+button.w/2,button.y+button.h/2,255,std::max(1,button.w-button.h/2),0,TextAlign::Center,buttonInk);
            else textInk(renderer,side==0?9:8,button.x+button.w/2,button.y+button.h/2,std::max(1,button.w-button.h/2),TextAlign::Center,0,buttonInk);
        }
        return;
    }
    if(page_==Page::SettingsRoot){
        text(renderer,33,width/2,layout.titleY,panelWidth-24);
        for(int row=0;row<4;++row){const auto box=layout.row(row);drawMenuItem(renderer,box,{row==selected_,false,true},colors_);
            values_[16+row].draw(renderer,font_,tr(settingsSectionNames[row]),box.x+12,box.y+box.h/2,255,box.w-24,box.h-4,TextAlign::Left,row==selected_?UiStyle::selectionInk(colors_):colors_.text);}
        return;
    }
    if(page_==Page::Power){
        utilityTitleText_.draw(renderer,headingFont_?headingFont_:font_,tr("Power"),width/2,layout.titleY,255,panelWidth-24);
        for(int row=0;row<2;++row){const auto box=layout.row(row);drawMenuItem(renderer,box,{row==selected_,false,true},colors_);
            textInk(renderer,row==0?3:4,box.x+12,box.y+box.h/2,box.w-24,TextAlign::Left,box.h-4,row==selected_?UiStyle::selectionInk(colors_):colors_.text);}
        return;
    }
    if(page_==Page::ScrapeMode) {
        const auto title=std::string(tr("Scrape"))+" · "+(screenScraperCovers_?"ScreenScraper":"Libretro");
        utilityTitleText_.draw(renderer,headingFont_?headingFont_:font_,title,width/2,layout.titleY,255,panelWidth-24);
    } else if(page_!=Page::Settings)text(renderer, page_==Page::Display?76 : page_==Page::Settings?33 : page_==Page::Interface?36 : page_==Page::Transitions?45 : page_==Page::DisplaySleep?40 : page_==Page::Context ? (systemContext_?29:30) : page_==Page::Language ? 26 : page_==Page::ScrapeMode ? (singleGame_?65:16) : page_ == Page::Options ? (quick_ ? 25 : 0) : page_ == Page::Restart ? 22 : pending_ == Request::Scrape ? 16 : 4+static_cast<int>(pending_), width/2, layout.titleY, panelWidth-24);

    const int optionLabels[] = {1,2,3,4,14,15,animationsEnabled_ ? 19 : 18};
    const int visible=layout.visibleRows(height,ControlHints::height,rows);
    const int selectedSlot=page_==Page::Settings?int(std::find(settingsSections[settingsSection_].begin(),settingsSections[settingsSection_].end(),selected_)-settingsSections[settingsSection_].begin()):selected_;
    const int first=std::clamp(selectedSlot-visible/2,0,rows-visible);
    const int gutter=listGutter(rows,visible,first,layout.width);
    if(page_==Page::Settings){UiStyle::color(renderer,colors_.panel);SDL_Rect titleBox{layout.left,layout.titleY-layout.rowHeight/2,layout.width,layout.rowHeight};SDL_RenderFillRect(renderer,&titleBox);
        utilityTitleText_.draw(renderer,headingFont_?headingFont_:font_,tr(settingsSectionNames[settingsSection_]),width/2,layout.titleY,255,panelWidth-24);}
    for (int slot = first; slot < first+visible; ++slot) {
        const int row=page_==Page::Settings?settingsSections[settingsSection_][slot]:slot;
        SDL_Rect rect=layout.row(slot-first);rect.w-=gutter;
        const bool applied=page_==Page::Language?Messages::languages()[row].id==currentLanguage_:
            page_==Page::Transitions?row==static_cast<int>(transition_):
            page_==Page::DisplaySleep?displaySleepMinutes[row]==sleepMinutes_:false;
        const bool picker=page_==Page::Language || page_==Page::Transitions || page_==Page::DisplaySleep;
        drawMenuItem(renderer,rect,{row==selected_,applied,true},colors_);
        const int quickLabels[]={33,20,21};
        if (page_==Page::Language) {
            languageText_[row].draw(renderer,font_,Messages::languages()[row].name,rect.x+12,rect.y+rect.h/2,255,rect.w-24-activeIndicatorWidth(rect),rect.h-4,TextAlign::Left,colors_.text);
            continue;
        }
        const int settingsLabels[]={34,35,75,uiSounds_?51:50,vibration_?53:52,68,78,82,84,85,86,90,92};
        const int themeLabels[]={animationsEnabled_?19:18,showMetadata_?37:38,49,79,94,88,91,93,97,98,99};
        int label = page_==Page::Display?(brightness_>=0 && row==0?77:39) : page_==Page::Settings?(row==16?96:row==15?95:row>=13?33:settingsLabels[row]) : page_==Page::Interface?themeLabels[row] :
            page_==Page::Transitions?(row==3?83:46+row) : page_==Page::DisplaySleep?41+row : page_==Page::Context ? (systemContext_?(row==0?14:row==1?62:row==2?80:81):(row==0?(favoriteContext_?32:31):row==1?59:row==2?60:row==4?61:row==5?81:89)) : page_==Page::ScrapeMode ? (row==0?8:26+row) : page_ == Page::Options ? (quick_ ? quickLabels[row] : optionLabels[row]) : page_==Page::Restart ? 23+row : 8+row;
        const char* value=nullptr;
        std::string brightnessValue;
        const auto toggle=[](bool enabled) { return tr(enabled?"ON":"OFF"); };
        if (page_==Page::Settings) {
            if (row==1) for (const auto& language:Messages::languages())
                if (language.id==currentLanguage_) value=language.name;

            if(row==17)value=toggle(backgroundMusic_);
            if(row==18 || row==23){brightnessValue=std::to_string(row==18?musicVolume_:effectsVolume_)+"%";value=brightnessValue.c_str();}
            if(row==19)value=themeTrackName_.c_str();
            if(row==21)value=tr(nativeThemeName_.c_str());
            if(row==20)value=tr(preferUserMusic_?"GAMES/bgm first":"Theme tracks only");
            if(row==16)value=tr(fontSize_=="bigger"?"Bigger":"Normal");
            if(row==7)value=deviceAudioVolume_<0?tr("Unavailable"):toggle(deviceAudioEnabled_);
            if(row==15){brightnessValue=deviceAudioVolume_<0?tr("Unavailable"):std::to_string(deviceAudioVolume_)+"%";value=brightnessValue.c_str();}
            if (row==3) { label=56;value=toggle(uiSounds_); }
            if (row==4) { label=57;value=toggle(vibration_); }
        } else if(page_==Page::Display) {
            if(brightness_>=0 && row==0){brightnessValue=std::to_string(brightness_)+"%";value=brightnessValue.c_str();}
            else value=tr(labels[sleepMinutes_==0?41:sleepMinutes_==1?42:sleepMinutes_==3?43:44]);
        } else if (page_==Page::Interface) {
            if (row==0) { label=54;value=tr(animationLevel_==AnimationLevel::Full?"Full effects":animationLevel_==AnimationLevel::Reduced?"Reduced":"Off"); }
            if (row==1) { label=55;value=toggle(showMetadata_); }
            if (row==2) value=tr(labels[transition_==SystemTransition::Rotate?83:46+static_cast<int>(transition_)]);
            if (row==3) value=tr(coverStyle_==CoverStyle::Flat?"Flat":"Case");
            if (row==5) value=toggle(uiAnimations_);
            if (row==6) value=toggle(systemNames_);
            if (row==7) value=toggle(highContrast_);
            if (row==8) value=toggle(navigationHints_);
            if (row==9) value=toggle(backgroundGradient_);
            if (row==10) value=toggle(swapMenuAB_);
            if (row==4) value=tr(screenEffect_=="scanlines"?"Scanlines":screenEffect_=="crt"?"CRT":"Off");
        } else if (page_==Page::Context) {
            if(row==(systemContext_?4:7) || row==(systemContext_?0:2))
                value=screenScraperCovers_?"ScreenScraper":"Libretro";
            else if(!systemContext_ && row==3)value="Libretro";
        } else if (page_==Page::Options && !quick_ && row==6) {
            label=54;value=tr(animationLevel_==AnimationLevel::Full?"Full effects":animationLevel_==AnimationLevel::Reduced?"Reduced":"Off");
        }
        const int padding=12;
        // Separate bounded columns keep translations and values from overlapping.
        const int valueWidth=std::max(1,(rect.w-3*padding)*2/5);
        const bool quickIcon=quick_ && page_==Page::Options;
        const int iconSpace=quickIcon?rect.h:0;
        const int nameWidth=value?std::max(1,rect.w-3*padding-valueWidth):rect.w-2*padding-(picker?activeIndicatorWidth(rect):0);
        // Sulle righe selezionate la scritta usa l inchiostro ad alto contrasto
        // (bianco o nero), altrimenti su Pip-Boy era verde su verde.
        const auto rowInk=row==selected_?UiStyle::selectionInk(colors_):colors_.text;
        if(quickIcon){
            const int size=std::min(TTF_FontHeight(font_),rect.h-6);
            const UiStyle::ActionIcon icons[]={UiStyle::ActionIcon::Settings,UiStyle::ActionIcon::Restart,UiStyle::ActionIcon::Power};
            UiStyle::actionIcon(renderer,{rect.x+padding,rect.y+(rect.h-size)/2,size,size},icons[row],rowInk);
        }
        if(quickIcon && row==0)values_[27].draw(renderer,font_,tr("Settings"),rect.x+padding+iconSpace,rect.y+rect.h/2,255,nameWidth-iconSpace,rect.h-4,TextAlign::Left,rowInk);
        else if(page_==Page::Settings && row==13)values_[29].draw(renderer,font_,tr("Power"),rect.x+padding,rect.y+rect.h/2,255,nameWidth,rect.h-4,TextAlign::Left,rowInk);
        else if(page_==Page::Settings && row==14)values_[28].draw(renderer,font_,tr("RetroRun FE"),rect.x+padding,rect.y+rect.h/2,255,nameWidth,rect.h-4,TextAlign::Left,rowInk);
        else if(page_==Page::Settings && (row==15 || row==23))zoneText_[slot-first].draw(renderer,font_,tr(row==15?"Master volume":"Sound effects volume"),rect.x+padding,rect.y+rect.h/2,255,nameWidth,rect.h-4,TextAlign::Left,rowInk);
        else if(page_==Page::Settings && row==22)values_[27].draw(renderer,font_,tr("Visible tabs"),rect.x+padding,rect.y+rect.h/2,255,nameWidth,rect.h-4,TextAlign::Left,rowInk);
        else if(page_==Page::Settings && row>=17){
            const char* names[]={"Background music","Music volume","Theme track","Music source","Theme"};
            zoneText_[slot-first].draw(renderer,font_,tr(names[row-17]),rect.x+padding,rect.y+rect.h/2,
                255,nameWidth,rect.h-4,TextAlign::Left,rowInk);
        }else if(page_==Page::Context && row==(systemContext_?4:7)){
            zoneText_[slot-first].draw(renderer,font_,tr("Cover provider"),rect.x+padding,rect.y+rect.h/2,
                255,nameWidth,rect.h-4,TextAlign::Left,rowInk);
        }else if(page_==Page::Context && !systemContext_ && row==3){
            zoneText_[slot-first].draw(renderer,font_,tr("Scrape with another name"),rect.x+padding,rect.y+rect.h/2,
                255,nameWidth,rect.h-4,TextAlign::Left,rowInk);
        }else textInk(renderer,label,rect.x+padding+iconSpace,rect.y+rect.h/2,nameWidth-iconSpace,TextAlign::Left,rect.h-4,rowInk);
        if(!value && page_==Page::Settings) {
            const int x=rect.x+rect.w-UiStyle::padding-3,y=rect.y+rect.h/2;
            UiStyle::color(renderer,colors_.label);
            const SDL_Point arrow[]={{x-4,y-5},{x+1,y},{x-4,y+5}};SDL_RenderDrawLines(renderer,arrow,3);
        }
        if (value) {
            const bool persistent=page_==Page::Interface || (page_==Page::Settings && (row==1 || row==3 || row==4 || row==7 || row==15 || row==16)) ||
                (page_==Page::Display && !(brightness_>=0 && row==0)) || (page_==Page::Options && !quick_ && row==6);
            const bool boolean=(page_==Page::Interface && (row<2 || row>=5)) || (page_==Page::Settings && (row==3 || row==4 || row==7)) || (page_==Page::Options && !quick_ && row==6);
            const bool enabled=page_==Page::Interface?(row==0?animationsEnabled_:row==5?uiAnimations_:row==6?systemNames_:row==7?highContrast_:row==8?navigationHints_:row==9?backgroundGradient_:row==10?swapMenuAB_:showMetadata_):
                page_==Page::Settings?(row==3?uiSounds_:row==7?deviceAudioEnabled_:vibration_):animationsEnabled_;
            const int marker=0;
            values_[row].draw(renderer,font_,value,rect.x+rect.w-padding,
                rect.y+rect.h/2,255,std::max(1,valueWidth-marker),rect.h-4,TextAlign::Right,
                row==selected_?UiStyle::selectionValueInk(colors_,boolean?(enabled?colors_.active:colors_.label):persistent?colors_.active:colors_.text):(boolean?(enabled?colors_.active:colors_.label):persistent?colors_.active:colors_.text));
        }
    }
}

void OptionsMenu::clearTextures()
{
    utilityHelpText_.clear();themePreview_.clear();
    confirmationTextWidth_=0;
    progressText_.clear();utilityAcceptText_.clear();utilityTitleText_.clear();
    SDL_DestroyTexture(utilityPreview_);utilityPreview_=nullptr;utilityPreviewAttempted_=false;
    previewCaption_.clear();previewTitle_.clear();previewDescription_.clear();previewFrame_.clear();
    for (auto& text : languageText_) text.clear();
    for (auto& text : zoneText_) text.clear();
    for (auto& text : accentText_) text.clear();
    for (auto& value : values_) value.clear();
    for (auto& texture : textures_) texture.clear();
}

void OptionsMenu::shutdown()
{
    clearTextures();
    if (font_) { TTF_CloseFont(font_); font_ = nullptr; }
    if (previewFont_) { TTF_CloseFont(previewFont_);previewFont_=nullptr; }
    if(headingFont_){TTF_CloseFont(headingFont_);headingFont_=nullptr;}
    fontAttempted_ = false;
}

std::string OptionsMenu::location() const {
    switch(page_){
    case Page::Closed:return {};
    case Page::SettingsRoot:return tr("Settings");
    case Page::Settings:return std::string(tr("Settings"))+" > "+tr(settingsSectionNames[settingsSection_]);
    case Page::Power:return std::string(tr("Settings"))+" > "+tr("System")+" > "+tr("Power");
    case Page::Interface:return std::string(tr("Settings"))+" > "+tr("Interface");
    case Page::Language:return std::string(tr("Settings"))+" > "+tr("Language");
    case Page::Display:return std::string(tr("Settings"))+" > "+tr("Display");
    case Page::DisplaySleep:return std::string(tr("Settings"))+" > "+tr("Display sleep");
    case Page::Transitions:return std::string(tr("Interface"))+" > "+tr("Transitions");
    case Page::DateTime:case Page::ManualClock:return tr("Date & Time");
    case Page::TimezoneRegion:case Page::TimezoneCity:return tr("Timezone");
    case Page::Firmware:return tr("Firmware");
    case Page::SystemFormats:return tr("Recognized extensions");
    case Page::Utility:case Page::UtilityConfirm:return utilityTitle_;
    case Page::Context:return tr("Game options");
    case Page::Restart:return tr("Restart");
    case Page::ScrapeMode:case Page::Scraping:return tr("Scrape");
    default:return tr("Options");
    }
}
