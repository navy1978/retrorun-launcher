#include "ui/UiViewport.h"
#include "ui/OptionsMenu.h"
#include "i18n/Messages.h"
#include <SDL_image.h>
#include "ui/QuickOverlayLayout.h"
#include "ui/ControlHints.h"
#include "launch/LauncherSession.h"
#include <stdexcept>
#include <iostream>

static void require(bool value, const char* message)
{
    if (!value) throw std::runtime_error(message);
}

int main(int argc, char** argv)
{
    (void)argc;
    try {
        using Action = OptionsMenu::Action;
        using Request = OptionsMenu::Request;
        using Page = OptionsMenu::Page;
        OptionsMenu menu;
        DateTimePicker clock;
        require(clock.set("2024-01-31 23:59"),"Valid clock not parsed");
        clock.adjust(1,1);require(clock.value()=="2024-02-29 23:59","Leap February must clamp day");
        clock.adjust(2,1);require(clock.value()=="2025-02-28 23:59","Year change must clamp leap day");
        clock.adjust(3,1);clock.adjust(4,1);require(clock.value()=="2025-02-28 00:00","Time fields must wrap");
        require(!clock.set("2026-02-30 12:00") && !clock.set("2026-01-01 00:00junk"),"Invalid date accepted");
        require(clock.set("2099-12-31 00:00"),"Upper bound date rejected");
        clock.adjust(2,1);require(clock.value()=="2020-12-31 00:00","Year range wrap failed");
        menu.openManualClock("2026-10-23 20:15");
        menu.handle(Action::Up);require(menu.manualClockValue()=="2026-10-24 20:15","Up must change focused day");
        menu.handle(Action::Right);menu.handle(Action::Down);
        require(menu.manualClockValue()=="2026-09-24 20:15","Right must select month, Down must decrease it");
        require(menu.handle(Action::Accept)==Request::ApplyClock,"Clock must require explicit apply");
        require(menu.handle(Action::Back)==Request::UtilityBack,"Clock cancel must return without apply");
        const auto setupQuestion=[&]{menu.openUtilityQuestion("RETROACHIEVEMENTS","RetroAchievements is not configured. Would you like to configure your account?","Configure");};
        setupQuestion();require(menu.page()==Page::UtilityConfirm,"Missing setup question");
        require(menu.handle(Action::Accept)==Request::UtilityBack,"Setup question must default to Cancel");
        setupQuestion();require(menu.handle(Action::Back)==Request::UtilityBack,"B must dismiss setup question");
        setupQuestion();menu.handle(Action::Left);require(menu.handle(Action::Accept)==Request::ConfirmUtility,"Configure action unavailable");
        std::vector<std::string> files(1000,"File");
        menu.openUtility("Files",files);menu.pageList(1,640,480);
        require(menu.utilitySelection()==6,"Utility paging must use six visible rows");
        for(int i=0;i<200;++i)menu.pageList(1,640,480);
        require(menu.utilitySelection()==999,"Utility paging did not clamp at last item");
        for(int i=0;i<200;++i)menu.pageList(-1,640,480);
        require(menu.utilitySelection()==0,"Utility paging did not clamp at first item");
        menu.openLanguage("en");menu.pageList(1,640,480);
        require(menu.selectedLanguage()=="en","Shoulders must not change a short language picker");
        menu.openContext(false,false);menu.handle(Action::Down);
        require(menu.handle(Action::Accept)==Request::ShowMetadata,"Game context metadata action missing");
        menu.openContext(false,false);menu.handle(Action::Down);menu.handle(Action::Down);menu.handle(Action::Accept);
        require(menu.page()==Page::Confirm && menu.scrapeSingleGame(),"Single-game scrape needs simple confirmation");
        require(menu.handle(Action::Accept)==Request::None && menu.page()==Page::Context,"Single-game scrape must default to Cancel");
        menu.handle(Action::Down);menu.handle(Action::Down);menu.handle(Action::Accept);menu.handle(Action::Left);
        require(menu.handle(Action::Accept)==Request::Scrape && menu.overwriteScraped(),"Confirmed single-game scrape must update its metadata");
        menu.openContext(false,false,true);menu.handle(Action::Down);menu.handle(Action::Down);menu.handle(Action::Accept);
        require(menu.page()==Page::Confirm,"Existing game metadata needs overwrite confirmation");
        menu.handle(Action::Back);require(menu.page()==Page::Context,"Back from game scrape must restore context");
        for(bool system:{false,true}){
            menu.openContext(system,false);for(int i=0;i<(system?1:4);++i)menu.handle(Action::Down);menu.handle(Action::Accept);
            require(menu.page()==Page::Confirm,"Metadata deletion must require confirmation");
            require(menu.handle(Action::Accept)==Request::None && menu.page()==Page::Context,"Metadata deletion must default to Cancel");
            for(int i=0;i<(system?1:4);++i)menu.handle(Action::Down);menu.handle(Action::Accept);menu.handle(Action::Left);
            require(menu.handle(Action::Accept)==(system?Request::ClearSystemMetadata:Request::ClearGameMetadata),"Metadata clear scope/confirmation wrong");
            menu.failed();menu.close();
        }
        menu.openContext(false);menu.handle(Action::Up);menu.handle(Action::Up);require(menu.handle(Action::Accept)==Request::ShowManual,"Manual must be available only in the game context");
        std::vector<int> grouped;
        for(int section=0;section<4;++section){
            menu.openSettings("en");require(menu.page()==Page::SettingsRoot,"Grouped settings root missing");
            for(int i=0;i<section;++i)menu.handle(Action::Down);
            menu.handle(Action::Accept);require(menu.page()==Page::Settings,"Category did not open");
            for(int id:settingsSections[section])grouped.push_back(id);
            menu.handle(Action::Back);require(menu.page()==Page::SettingsRoot,"Back lost category root");
            menu.handle(Action::Accept);require(menu.page()==Page::Settings,"Back lost selected category");
        }
        std::sort(grouped.begin(),grouped.end());require(grouped.size()==24,"Settings lost or duplicated");
        for(int i=0;i<24;++i)require(grouped[i]==i,"A setting disappeared from categories");
        menu.openSettings("en",17);require(menu.handle(Action::Accept)==Request::ToggleBackgroundMusic,"Background music toggle missing");
        menu.openSettings("en",18);require(menu.handle(Action::Accept)==Request::OpenMusicVolume,"Music volume missing");
        menu.openSettings("en",23);require(menu.handle(Action::Accept)==Request::OpenEffectsVolume,"Sound effects volume missing");
        menu.openSettings("en",14);require(menu.handle(Action::Accept)==Request::OpenFrontendSettings,"Global RetroRun FE settings missing");
        menu.openSettings("en",13);menu.handle(Action::Accept);require(menu.page()==Page::Power,"Power category link missing");
        menu.handle(Action::Accept);require(menu.page()==Page::Confirm && menu.handle(Action::Accept)==Request::None,"Power must default to Cancel");
        require(menu.page()==Page::Power,"Cancel lost the power page");menu.handle(Action::Back);
        require(menu.page()==Page::Settings,"Power Back lost System settings");
        menu.openSettings("en",12);require(menu.handle(Action::Accept)==Request::OpenBiosSource,"Persistent BIOS source setting missing");
        menu.openSettings("en",11);require(menu.handle(Action::Accept)==Request::OpenManuals,"Manual settings missing");
        menu.openSettings("en",16);require(menu.handle(Action::Accept)==Request::OpenFontSize,"Font-size preference missing");
        menu.setBrightness(50);menu.openSettings("en",2);menu.handle(Action::Accept);
        require(menu.page()==Page::Display,"Brightness must live under Display");
        require(menu.handle(Action::Left)==Request::BrightnessDown && menu.handle(Action::Right)==Request::BrightnessUp,"Brightness adjustments missing");
        require(menu.handle(Action::Accept)==Request::None,"Brightness must not wrap on A");
        menu.handle(Action::Down);require(menu.handle(Action::Left)==Request::None,"Screensaver must not change brightness");
        menu.handle(Action::Accept);require(menu.page()==Page::DisplaySleep,"Display must retain Screensaver picker");
        menu.handle(Action::Back);require(menu.page()==Page::Display,"Sleep picker must return to Display");
        menu.handle(Action::Back);require(menu.page()==Page::Settings,"Display must return to Settings");
        menu.setBrightness(-1);
        menu.openSettings("en",8);
        require(menu.handle(Action::Accept)==Request::OpenNetwork,"Internet must live under Settings");
        menu.openSettings("en",7);
        require(menu.handle(Action::Accept)==Request::ToggleDeviceAudio,"Audio must live under Settings");
        menu.openSettings("en",5);
        require(menu.handle(Action::Accept)==Request::OpenDateTime,"Date & Time must live under Settings");
        menu.openDateTime(true,DateFormat::YearMonthDay,{"America/New_York","Europe/Brussels","UTC"},"Europe/Brussels");
        menu.handle(Action::Down);require(menu.handle(Action::Accept)==Request::CycleDateFormat,"Date format control unavailable");
        menu.handle(Action::Down);require(menu.handle(Action::Accept)==Request::ToggleClockFormat,"12/24-hour control unavailable");
        menu.handle(Action::Up);menu.handle(Action::Up);menu.handle(Action::Accept);
        require(menu.page()==Page::TimezoneRegion,"Timezone picker must begin with areas");
        menu.handle(Action::Accept);require(menu.page()==Page::TimezoneCity,"Area did not open its cities");
        require(menu.handle(Action::Accept)==Request::SetTimezone && menu.selectedTimezone()=="Europe/Brussels","Timezone selection changed the IANA identifier");
        menu.handle(Action::Back);require(menu.page()==Page::Settings,"Back from Date & Time did not return to Settings");
        menu.openDateTime(true,DateFormat::YearMonthDay,{},"");
        require(menu.handle(Action::Accept)==Request::CycleDateFormat,"Unsupported OS must retain portable date/time controls");
        menu.openFirmware("Missing firmware");
        require(menu.page()==Page::Firmware,"Firmware warning unavailable");
        require(menu.handle(Action::Accept)==Request::None && !menu.isOpen(),"Firmware warning must default to Cancel");
        menu.openFirmware("Missing firmware");menu.handle(Action::Left);
        require(menu.handle(Action::Accept)==Request::ContinueLaunch && !menu.isOpen(),"Explicit firmware acknowledgement must resume normal launch");
        menu.openFirmware("Missing firmware");menu.handle(Action::Back);
        require(!menu.isOpen(),"Back must dismiss warning without launch");
        for (int row = 1; row <= 3; ++row) {
            menu.open();
            for (int i = 0; i < row; ++i) require(menu.handle(Action::Down) == Request::None, "Navigation triggered an action");
            require(menu.handle(Action::Accept) == Request::None, "Missing confirmation");
            require(menu.page() == Page::Confirm, "Confirmation not displayed");
            require(menu.handle(Action::Accept) == Request::None, "Cancel must be the confirmation default");
            require(menu.page() == Page::Options, "Cancel did not return to options");
            for (int i = 0; i < row; ++i) menu.handle(Action::Down);
            menu.handle(Action::Accept);
            menu.handle(Action::Back);
            require(menu.page() == Page::Options, "Back did not cancel confirmation");
            for (int i = 0; i < row; ++i) menu.handle(Action::Down);
            menu.handle(Action::Accept);
            menu.handle(Action::Left);
            require(menu.handle(Action::Accept) == static_cast<Request>(row), "Wrong confirmed action");
            require(menu.handle(Action::Accept) == Request::None, "Repeated input triggered duplicate operation");
            menu.close();
            require(menu.page() == Page::Stopping, "Stopping state should ignore input");
            menu.rejectPendingAction();
            require(menu.page()==Page::Closed,"Rejected operation must release Please wait state");
            menu.open();
            menu.failed();
            menu.handle(Action::Back);
            require(menu.page() == Page::Options, "Failure did not recover");
            menu.close();
        }
        menu.open();
        menu.handle(Action::Accept);
        require(!menu.isOpen(), "Resume should close menu");
        menu.open();
        for(int i=0;i<4;++i) menu.handle(Action::Down);
        require(menu.handle(Action::Accept)==Request::None && menu.page()==Page::ScrapeMode,"Scrape needs mode selection");
        menu.handle(Action::Down);
        require(menu.handle(Action::Accept)==Request::Scrape && !menu.overwriteScraped(),"Missing-only scrape not requested");
        menu.openContext(true);menu.handle(Action::Accept);menu.handle(Action::Down);menu.handle(Action::Down);
        require(menu.handle(Action::Accept)==Request::Scrape && menu.overwriteScraped(),"Overwrite scrape not requested");
        menu.openQuick();menu.handle(Action::Down);menu.handle(Action::Accept);menu.handle(Action::Back);
        require(menu.page()==Page::Options,"B must leave Restart selection");
        menu.showScrape("Scraping: 0 / 1");
        require(menu.handle(Action::Accept)==Request::CancelScrape,"Scrape cannot be cancelled");
        menu.handle(Action::Back);
        require(!menu.isOpen(),"Background scrape should allow hiding progress");
        menu.updateScrape("Matched 1",false);
        require(!menu.isOpen(),"Background completion must not reopen the menu");
        menu.open();
        for(int i=0;i<5;++i) menu.handle(Action::Down);
        require(menu.handle(Action::Accept)==Request::Refresh && !menu.isOpen(),"Refresh action failed");
        menu.open();
        menu.handle(Action::Up);
        require(menu.handle(Action::Accept)==Request::ToggleAnimations && menu.page()==Page::Options,
                "Animation toggle must remain in options without a power-action confirmation");
        menu.setAnimationsEnabled(true);
        require(menu.handle(Action::Accept)==Request::ToggleAnimations,"Animation toggle must remain reusable");
        menu.handle(Action::Back);

        menu.openLanguage("en");
        require(menu.page()==Page::Language,"Language screen unavailable");
        require(menu.handle(Action::Accept)==Request::ChangeLanguage && menu.selectedLanguage()=="en","English choice failed");
        menu.handle(Action::Down);
        require(menu.handle(Action::Accept)==Request::ChangeLanguage && menu.selectedLanguage()=="it","Italian choice failed");
        menu.handle(Action::Back); require(!menu.isOpen(),"B must close language screen");
        menu.openLanguage("it");
        require(menu.handle(Action::Accept)==Request::ChangeLanguage && menu.selectedLanguage()=="it","Current language not selected");
        menu.handle(Action::Up);
        require(menu.handle(Action::Accept)==Request::ChangeLanguage && menu.selectedLanguage()=="en","Language wrapping failed");
        menu.close();

        // START keeps Settings accessible independently of the visible tabs.
        menu.openQuick();
        require(menu.handle(Action::Accept)==Request::OpenSettings,"Settings must be the first quick action");
        menu.openSettings("en");
        menu.handle(Action::Accept);
        menu.handle(Action::Back);
        menu.handle(Action::Back);
        require(menu.page()==Page::Options && menu.handle(Action::Accept)==Request::OpenSettings,
                "Back from quick Settings must return to the shortcut");
        menu.openSettings("en");
        menu.openUtility("Visible tabs",{"Systems"});
        menu.openSettings("en",22);
        menu.handle(Action::Back);
        menu.handle(Action::Back);
        require(menu.page()==Page::Options,"Settings submenus must preserve the quick-menu origin");
        menu.handle(Action::Back);
        menu.openSettings("en");
        menu.handle(Action::Back);
        require(!menu.isOpen(),"Settings opened from Tools must return to the launcher");
        menu.openSettings("en",22);
        require(menu.handle(Action::Accept)==Request::OpenTabVisibility,"Visible tabs setting is missing");
        for (const auto request : {Request::RestartLauncher,Request::Reboot,Request::PowerOff}) {
            auto enter=[&] {
                menu.openQuick();
                if (request==Request::PowerOff) { menu.handle(Action::Up); menu.handle(Action::Accept); }
                else if (request==Request::Scrape) menu.handle(Action::Accept);
                else {
                    menu.handle(Action::Down);menu.handle(Action::Accept);
                    require(menu.page()==Page::Restart,"Restart must offer Launcher/Device");
                    if (request==Request::Reboot) menu.handle(Action::Down);
                    menu.handle(Action::Accept);
                }
                require(menu.page()==(request==Request::Scrape?Page::ScrapeMode:Page::Confirm),"Quick action lacks confirmation");
            };
            enter();
            require(menu.handle(Action::Accept)==Request::None,"Quick confirmation must default to Cancel");
            enter(); menu.handle(request==Request::Scrape?Action::Down:Action::Left);
            require(menu.handle(Action::Accept)==request,"Quick menu confirmed the wrong action");
            require(menu.handle(Action::Accept)==Request::None,"Quick action was submitted twice");
        }
        menu.openQuick(); menu.handle(Action::Down);menu.handle(Action::Accept);
        menu.handle(Action::Back); require(menu.page()==Page::Options,"B must leave Restart submenu");
        menu.handle(Action::Back); require(!menu.isOpen(),"B must close quick menu");

        // Confirmation uses spatial, non-wrapping controls. Vertical input must
        // never accidentally select OK, and Cancel must reset on every entry.
        const auto confirmPowerOff=[&] {
            menu.openQuick();menu.handle(Action::Up);menu.handle(Action::Accept);
            require(menu.page()==Page::Confirm,"Shutdown question unavailable");
        };
        confirmPowerOff();menu.handle(Action::Up);menu.handle(Action::Down);
        require(menu.handle(Action::Accept)==Request::None && menu.page()==Page::Options,
                "Vertical input changed default Cancel");
        confirmPowerOff();menu.handle(Action::Left);menu.handle(Action::Left);menu.handle(Action::Right);
        require(menu.handle(Action::Accept)==Request::None && menu.page()==Page::Options,
                "Right must select Cancel without wrapping");
        confirmPowerOff();menu.handle(Action::Left);menu.handle(Action::Back);
        require(menu.page()==Page::Options,"B must cancel even when OK was selected");
        confirmPowerOff();
        require(menu.handle(Action::Accept)==Request::None,"Reopened confirmation did not reset Cancel");
        confirmPowerOff();menu.handle(Action::Left);menu.handle(Action::Left);
        require(menu.handle(Action::Accept)==Request::PowerOff,"Left must select OK without wrapping");

        for (const bool favorite:{false,true}) {
            menu.openContext(false,favorite);
            require(menu.page()==Page::Context,"Game context unavailable");
            menu.handle(Action::Back);
            require(!menu.isOpen(),"B must dismiss context without an action");
            menu.openContext(false,favorite);
            require(menu.handle(Action::Accept)==Request::ToggleFavorite && !menu.isOpen(),"Favorite action must use the existing pipeline once");
            require(menu.handle(Action::Accept)==Request::None,"Context submitted duplicate action");
        }
        menu.openContext(true);menu.handle(Action::Accept);
        require(menu.page()==Page::ScrapeMode,"System context must ask scrape mode");
        menu.handle(Action::Back);require(menu.page()==Page::Context,"B must restore system context");
        menu.handle(Action::Accept);menu.handle(Action::Down);
        require(menu.handle(Action::Accept)==Request::Scrape && !menu.overwriteScraped(),"Context scrape mode ignored");

        menu.openContext(true);menu.handle(Action::Down);menu.handle(Action::Down);
        require(menu.handle(Action::Accept)==Request::ShowSystemFormats,"System context must offer recognized extensions");
        menu.openSystemFormats("Super Nintendo",{".sfc",".smc"});
        require(menu.page()==Page::SystemFormats && menu.handle(Action::Accept)==Request::None,"Formats must be read-only");
        menu.handle(Action::Back);require(menu.page()==Page::Context && menu.handle(Action::Accept)==Request::ShowSystemFormats,"B must restore the formats context entry");
        for(bool system:{false,true}){
            menu.openContext(system);menu.handle(Action::Up);
            require(menu.handle(Action::Accept)==Request::ToggleScrapeProvider,"Cover provider must be selectable in both contexts");
            menu.setScreenScraperCovers(true);
            menu.handle(Action::Up);if(!system)menu.handle(Action::Up);
            require(menu.handle(Action::Accept)==Request::ShowCoreSelection,"Core choice must exist in system and game contexts");
        }
        menu.openSettings("it",6);
        require(menu.handle(Action::Accept)==Request::OpenAchievementsSettings,"Achievements configuration must live under Settings");
        menu.openUtility("SCRIPTS",{"Remove macOS metadata files"});
        require(menu.handle(Action::Accept)==Request::UtilitySelect,"Utility selection failed");
        menu.confirmUtility("REMOVE MACOS METADATA FILES?");
        require(menu.handle(Action::Accept)==Request::None && menu.page()==Page::Utility,"Cleanup must default to Cancel");
        menu.confirmUtility("REMOVE MACOS METADATA FILES?");menu.handle(Action::Left);
        require(menu.handle(Action::Accept)==Request::ConfirmUtility,"Confirmed cleanup did not reach the backend");
        menu.openUtility("FILE DETAILS",{"read-only"},false);
        require(menu.handle(Action::Accept)==Request::None && menu.handle(Action::Back)==Request::UtilityBack,"Read-only utility must not select or execute anything");
        menu.openSettings("it",0);
        require(menu.page()==Page::Settings,"Settings root unavailable");
        menu.handle(Action::Accept);require(menu.page()==Page::Interface,"Theme must live under Settings");
        require(menu.handle(Action::Accept)==Request::ToggleAnimations,"Theme animations action wrong");
        for(int i=0;i<5;++i)menu.handle(Action::Down);
        require(menu.handle(Action::Accept)==Request::ToggleUiAnimations,"Dedicated artwork animations control missing");
        menu.handle(Action::Down);require(menu.handle(Action::Accept)==Request::ToggleSystemNames,"System text presentation control missing");
        for(int i=0;i<6;++i)menu.handle(Action::Up);
        menu.handle(Action::Down);require(menu.handle(Action::Accept)==Request::ToggleMetadata,"Theme metadata action wrong");
        menu.handle(Action::Down);menu.handle(Action::Accept);require(menu.page()==Page::Transitions,"Transition picker unavailable");
        menu.handle(Action::Down);require(menu.handle(Action::Accept)==Request::SetTransition && menu.selectedTransition()==SystemTransition::Fade,"Fade choice wrong");
        menu.handle(Action::Down);require(menu.handle(Action::Accept)==Request::ToggleCoverStyle,"Cover style must live under Theme");
        menu.handle(Action::Up);menu.setTransition(SystemTransition::Fade);menu.handle(Action::Accept);
        require(menu.page()==Page::Transitions,"Cannot reopen transition picker");
        menu.handle(Action::Down);require(menu.handle(Action::Accept)==Request::SetTransition && menu.selectedTransition()==SystemTransition::Rotate,"Rotate choice wrong");
        menu.setTransition(SystemTransition::Rotate);menu.handle(Action::Down);
        menu.setCoverStyle(CoverStyle::Case);
        menu.handle(Action::Back);menu.handle(Action::Down);menu.handle(Action::Down);menu.handle(Action::Accept);
        require(menu.page()==Page::Language && menu.selectedLanguage()=="it","Language must live under Settings");
        menu.handle(Action::Back);require(menu.page()==Page::Settings,"Language back should preserve Settings location");
        menu.handle(Action::Down);menu.handle(Action::Accept);require(menu.page()==Page::Display,"Display settings unavailable");
        menu.handle(Action::Accept);require(menu.page()==Page::DisplaySleep,"Sleep picker unavailable");
        menu.handle(Action::Down);require(menu.handle(Action::Accept)==Request::SetDisplaySleep && menu.selectedSleepMinutes()==5,"Sleep choice wrong");
        menu.handle(Action::Back);require(menu.page()==Page::Settings,"B should return from Display to Settings");
        menu.handle(Action::Back);require(menu.page()==Page::SettingsRoot,"B should restore the settings categories");menu.handle(Action::Back);require(!menu.isOpen(),"B should close Settings");
        menu.openSettings("en",3);
        require(menu.handle(Action::Accept)==Request::ToggleUiSounds && menu.page()==Page::Settings,"UI sounds must be a reusable Settings toggle");
        menu.setUiSoundsEnabled(true);
        require(menu.handle(Action::Accept)==Request::ToggleUiSounds,"UI sounds toggle lost selection");
        menu.handle(Action::Back);

        menu.openSettings("en",4);
        require(menu.handle(Action::Accept)==Request::ToggleVibration,"Notification vibration toggle unavailable");
        menu.setVibrationEnabled(false);
        require(menu.handle(Action::Accept)==Request::ToggleVibration,"Vibration toggle lost Settings selection");
        menu.handle(Action::Back);

        LauncherSession session(argv[0], "/tmp/systems with spaces.cfg", "/tmp/selection");
        const auto args = session.prepareRestart("gb", "/storage/roms/gb/Tetris.gb");
        require(args.size() == 7 && args[2] == "--resume" && args[3] == "gb" &&
                args[4] == "/storage/roms/gb/Tetris.gb" && args[5] == "--state",
                "Restart should preserve explicit selection and checkpoint");

        require(SDL_setenv("SDL_VIDEODRIVER", "dummy", 1) == 0 && SDL_Init(SDL_INIT_VIDEO) == 0, "SDL init failed");
        require(TTF_Init() == 0, "TTF init failed");
        {
            auto* wide=SDL_CreateRGBSurfaceWithFormat(0,1920,1152,32,SDL_PIXELFORMAT_ARGB8888);
            require(wide,"High-resolution viewport surface failed");
            auto* scaled=SDL_CreateSoftwareRenderer(wide);
            require(scaled,"High-resolution viewport renderer failed");
            configureUiViewport(scaled);
            int width=0,height=0;
            getUiViewportSize(scaled,&width,&height);
            require(width==800 && height==480,"RG552 viewport must preserve its 5:3 aspect ratio");
            const auto compact=logicalUiSize(640,480);
            require(compact.x==0 && compact.y==0,"Compact displays must keep their native UI viewport");
            auto* target=SDL_CreateTexture(scaled,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_TARGET,width,height);
            require(target && SDL_SetRenderTarget(scaled,target)==0 && SDL_SetRenderTarget(scaled,nullptr)==0,
                    "Viewport must support transition and effects render targets");
            SDL_DestroyTexture(target);
            getUiViewportSize(scaled,&width,&height);
            require(width==800 && height==480,"Render target handoff must restore the logical viewport");
            SDL_SetRenderDrawColor(scaled,0,0,0,255);SDL_RenderClear(scaled);
            SDL_SetRenderDrawColor(scaled,255,255,255,255);
            const SDL_Rect sample{100,100,100,100};
            SDL_RenderFillRect(scaled,&sample);SDL_RenderPresent(scaled);
            const auto* row=reinterpret_cast<const Uint32*>(static_cast<const Uint8*>(wide->pixels)+360*wide->pitch);
            require(row[300]==0xffffffffu && row[220]==0xff000000u,
                    "Logical coordinates must scale to the native panel after a render target handoff");
            SDL_DestroyRenderer(scaled);SDL_FreeSurface(wide);
        }

        TTF_Font* measureFont=nullptr;
        for(const char* path:{"/System/Library/Fonts/Supplemental/Arial.ttf","/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf","/usr/share/fonts/TTF/DejaVuSans.ttf","/usr/share/fonts/liberation/LiberationSans-Regular.ttf"}){measureFont=TTF_OpenFont(path,QuickOverlayLayout::fontSize);if(measureFont)break;}
        require(measureFont,"Confirmation measurement font unavailable");int longestLabel=0;TTF_SizeUTF8(measureFont,"Cancel",&longestLabel,nullptr);
        SDL_Surface* surface = SDL_CreateRGBSurfaceWithFormat(0, 640, 480, 32, SDL_PIXELFORMAT_ARGB8888);
        require(surface != nullptr, "Surface failed");
        SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(surface);
        require(renderer != nullptr, "Renderer failed");
        const QuickOverlayLayout stateLayout(640,480);
        const auto renderState=[&](const char* preview) {
            SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);menu.render(renderer,640,480);
            if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR"))SDL_SaveBMP(surface,(std::filesystem::path(directory)/(std::string(preview)+".bmp")).c_str());
        };
        menu.openInterface(4);require(menu.handle(Action::Accept)==Request::OpenScreenEffect,"Returning from screen effects must preserve its parent selection");
        menu.openSettings("it",21);require(menu.handle(Action::Accept)==Request::OpenNativeTheme,"Theme chooser missing from Appearance");
        menu.handle(Action::Down);require(menu.handle(Action::Accept)==Request::OpenThemeTracks,"Theme tracks must be grouped with Theme");
        menu.openInterface(8);require(menu.handle(Action::Accept)==Request::ToggleNavigationHints,"Global navigation hints control missing");
        menu.openInterface(4);renderState("screen-effect-label");
        {const QuickOverlayLayout layout(640,480);const int visible=layout.visibleRows(480,ControlHints::height,9);const auto box=layout.row(4-std::clamp(4-visible/2,0,9-visible));int ink=0;
         for(int y=box.y+2;y<box.y+box.h-2;++y)for(int x=box.x+12;x<box.x+box.w/2;++x){const auto p=static_cast<Uint32*>(surface->pixels)[y*surface->pitch/4+x];ink+=(p&0xffffff)==0xffffff;}
         require(ink>20,"Screen effect row must render its label, not only the value");}
        {auto* compact=SDL_CreateRGBSurfaceWithFormat(0,480,320,32,SDL_PIXELFORMAT_ARGB8888);auto* drawing=SDL_CreateSoftwareRenderer(compact);
         menu.clearTextures();menu.openUtility("CONTROLLER TEST",{"D-pad","Buttons","Shoulders","Triggers","Left stick","Right stick"},false);menu.setUtilityFullScreen();
         SDL_SetRenderDrawColor(drawing,18,18,22,255);SDL_RenderClear(drawing);menu.render(drawing,480,320);
         QuickOverlayLayout layout(480,320);layout.rowTop=2*layout.rowHeight;const auto row=layout.row(5);int ink=0;
         for(int y=row.y;y<row.y+row.h;++y)for(int x=layout.left+12;x<240;++x){const auto p=static_cast<Uint32*>(compact->pixels)[y*compact->pitch/4+x];ink+=((p>>16)&255)>180 && ((p>>8)&255)>180 && (p&255)>180;}
         require(ink>20,"Compact controller diagnostics must display the sixth/right-stick row");
         if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR"))SDL_SaveBMP(compact,(std::filesystem::path(directory)/"controller-480.bmp").c_str());
         menu.clearTextures();SDL_DestroyRenderer(drawing);SDL_FreeSurface(compact);}
        std::string document;for(int row=0;row<80;++row)document+="License line "+std::to_string(row)+" — source and attribution\n";
        const auto snapshot=[&]{std::vector<Uint32> p(640*480);require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,p.data(),640*4)==0,"Text viewer readback failed");return p;};
        menu.openUtilityText("LICENSE AND SOURCE",document);renderState("text-reader-top");const auto textTop=snapshot();
        menu.handle(Action::Down);renderState("text-reader-down");const auto textDown=snapshot();require(textDown!=textTop,"Utility body ignored Down");
        menu.pageList(-1,640,480);renderState("text-reader-reset");require(snapshot()==textTop,"Utility body Page Up did not clamp at top");
        require(menu.setPageTriggers(false,true,100),"Utility trigger did not page immediately");renderState("text-reader-trigger");require(snapshot()!=textDown,"Trigger did not advance farther than one line");
        require(menu.updatePaging(450),"Held utility trigger did not repeat");menu.close();require(!menu.updatePaging(9999),"Closed utility continued paging");
        menu.openUtility("BATTERY",files,false);menu.setUtilityFullScreen();renderState("battery-reader");
        menu.handle(Action::Up);require(menu.utilitySelection()==0,"Read-only diagnostic wrapped above top");
        require(menu.setPageTriggers(false,true,100),"Diagnostic trigger ignored page");require(menu.utilitySelection()>1,"Diagnostic trigger moved only one row");
        menu.openManualClock("2026-10-23 20:15");renderState("date-time-picker");
        menu.handle(Action::Right);menu.handle(Action::Up);renderState("date-time-picker-month");
        const auto goldCheck=[&](int row,SDL_Color accent=defaultThemeColors.active) {
            const auto rect=stateLayout.row(row);int count=0;
            const Uint32 color=0xff000000u|(Uint32(accent.r)<<16)|(Uint32(accent.g)<<8)|accent.b;
            for(int y=rect.y;y<rect.y+rect.h;++y)for(int x=rect.x+rect.w-12-activeIndicatorWidth(rect);x<rect.x+rect.w-12;++x)
                count+=static_cast<Uint32*>(surface->pixels)[y*surface->pitch/4+x]==color;
            return count>10;
        };
        const auto focused=[&](int row) {
            const auto rect=stateLayout.row(row);
            const auto fill=UiStyle::selectionFill(defaultThemeColors);
            const Uint32 pixel=SDL_MapRGBA(surface->format,fill.r,fill.g,fill.b,fill.a);
            return static_cast<Uint32*>(surface->pixels)[(rect.y+2)*surface->pitch/4+rect.x+8]==pixel;
        };
        menu.showScrape("Preparing Libretro scrape...");
        menu.updateScrape("Matched 106 | Unmatched 0 | Failed 0 | Skipped 1\nCovers 83 | Without artwork 24",false);
        renderState("scrape-result-artwork-counts");
        require(menu.page()==Page::Result,"Artwork summary changed result modal behavior");
        menu.handle(Action::Back);
        menu.openSystemFormats("Super Nintendo",{".sfc",".smc"});renderState("recognized-extensions-snes");
        menu.handle(Action::Back);
        menu.openLanguage("it");renderState("language-it-focused-it");
        require(focused(1) && goldCheck(1) && !goldCheck(0),"Applied language must show gold independently of focus");
        menu.handle(Action::Up);renderState("language-it-focused-en");
        require(focused(0) && goldCheck(1) && !goldCheck(0),"Moving focus must not move the applied language check");
        require(menu.handle(Action::Accept)==Request::ChangeLanguage,"Language must request application");
        renderState("language-pending-en");
        require(goldCheck(1) && !goldCheck(0),"A request alone must not claim that a language was applied");
        menu.openLanguage("en");renderState("language-en-applied");
        require(focused(0) && goldCheck(0) && !goldCheck(1),"Reopening must reflect the supplied configured language");
        menu.close();menu.openLanguage("en");renderState("language-en-reopened");
        require(goldCheck(0) && !goldCheck(1),"Configured language must remain marked on reopening");
        ThemeColors customState;customState.active={40,210,120,255};menu.setThemeColors(customState);renderState("language-custom-palette");
        require(goldCheck(0,customState.active) && focused(0),"Theme status color must change without replacing red focus");
        menu.setThemeColors(defaultThemeColors);
        menu.openUtility("GAME CORE",{"Use system default","Gambatte — Stable","Gambatte — User override"});menu.setUtilityActive(1);
        renderState("core-stable-applied-default-focused");
        require(focused(0) && goldCheck(1) && !goldCheck(0),"Core focus must remain independent of saved choice");
        menu.handle(Action::Down);renderState("core-stable-applied-focused");
        require(focused(1) && goldCheck(1),"Applied core and focus must coexist");
        menu.openUtility("ADVANCED GAME OPTIONS",{"Core","Aspect ratio","Pixel perfect"});
        menu.setUtilityValues({"","4:3","OFF"},{false,false,false});renderState("runtime-settings-inherited-values");
        require(!goldCheck(0) && !goldCheck(1) && !goldCheck(2),"Settings rows must not inherit a previous picker check");
        menu.openUtility("ADVANCED GAME OPTIONS",std::vector<std::string>(20,"Option"));
        menu.setUtilityHelp("A long option description that is allowed to scroll inside its own panel.");
        renderState("advanced-game-options-three-line-help");
        menu.pageList(1,480,320);
        require(menu.utilitySelection()==3,"Three-line help must leave three option rows in the handheld viewport");
        menu.openUtility("ADVANCED GAME OPTIONS",{"Core","Aspect ratio","Pixel perfect"});
        renderState("advanced-game-options-rounded");
        const auto advancedPanel=stateLayout.panel(3,480,ControlHints::height);
        const auto pixels=snapshot();
        const auto outside=pixels[(advancedPanel.y-1)*640+advancedPanel.x];
        require(pixels[advancedPanel.y*640+advancedPanel.x]==outside &&
                pixels[advancedPanel.y*640+advancedPanel.x+18]!=outside,
            "Advanced Game Options must use the shared rounded window");

        menu.setUtilityValues({"","4:3","OFF"},{false,true,false});renderState("runtime-settings-values");
        require(!goldCheck(2),"An OFF value must not acquire an enabled-state check");
        menu.setTransition(SystemTransition::Slide);menu.openSettings("en",0);menu.handle(Action::Accept);
        menu.handle(Action::Down);menu.handle(Action::Down);menu.handle(Action::Accept);menu.handle(Action::Down);
        renderState("transition-slide-focused-fade");
        require(goldCheck(1) && !goldCheck(2) && focused(2),"Transition focus must remain independent of the applied value");
        require(menu.handle(Action::Accept)==Request::SetTransition,"Transition request missing");
        menu.handle(Action::Accept);renderState("transition-unacknowledged");
        require(goldCheck(1) && !goldCheck(2),"Unacknowledged transition must not alter applied state");
        menu.setTransition(SystemTransition::Fade);renderState("transition-fade-applied");
        require(goldCheck(2) && !goldCheck(1),"Applied transition acknowledgement must move the check");
        const auto goldValueCount=[&](int row) {
            const auto rect=QuickOverlayLayout(640,480).row(row);int count=0;
            const auto* pixels=static_cast<Uint32*>(surface->pixels);
            for(int y=rect.y;y<rect.y+rect.h;++y)for(int x=rect.x+rect.w*3/5;x<rect.x+rect.w;++x)
                count+=pixels[y*surface->pitch/4+x]==0xffffcd40u;
            return count;
        };
        menu.setUiSoundsEnabled(false);menu.setVibrationEnabled(false);menu.openSettings("en",3);
        renderState("settings-audio-off-focused");
        require(focused(2) && goldValueCount(2)==0,"OFF must not have an enabled check or gold value, including when focused");
        menu.setUiSoundsEnabled(true);menu.setVibrationEnabled(true);renderState("settings-audio-on-focused");
        require(focused(2) && goldValueCount(2)>0,"Enabled state and red focus must coexist");
        menu.handle(Action::Up);renderState("settings-audio-on-unfocused");
        require(goldValueCount(2)>0,"Enabled indication must survive moving focus");
        SDL_Rect disabled{10,10,120,32};drawMenuItem(renderer,disabled,{true,true,false},defaultThemeColors);
        require(static_cast<Uint32*>(surface->pixels)[12*surface->pitch/4+18]==0xff1e1e1eu,"Disabled rows must not acquire focus red");
        int disabledPixels=0;
        for(int y=disabled.y;y<disabled.y+disabled.h;++y)for(int x=disabled.x+disabled.w-36;x<disabled.x+disabled.w;++x)
            disabledPixels+=static_cast<Uint32*>(surface->pixels)[y*surface->pitch/4+x]==0xff919196u;
        require(disabledPixels>10,"Disabled state indicators must remain grey");
        menu.openUtility("ACHIEVEMENTS",{"A long achievement title that must remain readable","Another trophy"});
        menu.setUtilityPreview({},"Unlocked",false);
        menu.setUtilityPreviewDetails("A long achievement title that must remain readable", "Complete this challenge without losing a life. This realistic description continues across several lines and must scroll vertically when it exceeds the available space.");
        renderState("achievement-details");
        const auto ink=[&](SDL_Rect area){int count=0;const auto* pixels=static_cast<Uint32*>(surface->pixels);for(int y=area.y;y<area.y+area.h;++y)for(int x=area.x;x<area.x+area.w;++x){const auto c=pixels[y*surface->pitch/4+x];count+=((c>>16)&255)>180 && ((c>>8)&255)>180 && (c&255)>180;}return count;};
        require(ink({320,134,260,26})>40,"Achievement detail title missing");
        require(ink({320,345,260,70})>40,"Achievement detail description missing");
        for (const bool favorite:{false,true}) { menu.openContext(false,favorite);menu.render(renderer,640,480); }
        menu.openContext(true);menu.render(renderer,640,480);menu.handle(Action::Accept);menu.render(renderer,640,480);
        menu.openLanguage("it"); menu.render(renderer,640,480);
        menu.openUtility("CONTINUE PLAYING",{"Slot 1","Slot 3","Start new game"});
        menu.setUtilityPreview({},"22/10/2026 21:14");menu.render(renderer,640,480);
        require(menu.handle(Action::Down)==Request::None && menu.utilitySelection()==1,"State picker selection changed launch semantics");
        require(menu.handle(Action::Accept)==Request::UtilitySelect,"State picker did not use utility confirmation");
        menu.render(renderer,640,480);
        if(const char* output=SDL_getenv("RETRORUN_PREVIEW_DIR"))IMG_SavePNG(surface,(std::filesystem::path(output)/"state-picker.png").c_str());
        menu.setUtilityPreview({},"Start without loading a state",false);
        SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);menu.render(renderer,640,480);SDL_RenderPresent(renderer);
        const auto empty=static_cast<Uint32*>(surface->pixels)[220*surface->pitch/4+450];
        require(empty==0xff18181cu,"Start new game must show no image, missing-image icon or artwork frame");
        if(const char* output=SDL_getenv("RETRORUN_PREVIEW_DIR"))IMG_SavePNG(surface,(std::filesystem::path(output)/"state-picker-start-new.png").c_str());
        require(menu.handle(Action::Back)==Request::UtilityBack,"State picker did not preserve Back");
        menu.openQuick();SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);menu.render(renderer,640,480);
        if(const char* output=SDL_getenv("RETRORUN_PREVIEW_DIR")){
            SDL_SaveBMP(surface,(std::filesystem::path(output)/"quick-menu-device.bmp").c_str());
            menu.handle(Action::Down);menu.handle(Action::Accept);SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);menu.render(renderer,640,480);
            SDL_SaveBMP(surface,(std::filesystem::path(output)/"restart-device.bmp").c_str());
            menu.handle(Action::Down);menu.handle(Action::Accept);SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);menu.render(renderer,640,480);
            SDL_SaveBMP(surface,(std::filesystem::path(output)/"restart-device-confirm.bmp").c_str());
        }
        menu.handle(Action::Down); menu.handle(Action::Accept);
        menu.render(renderer,640,480);
        menu.handle(Action::Accept); menu.render(renderer,640,480);
        menu.handle(Action::Back); menu.handle(Action::Back); menu.handle(Action::Back);
        menu.open();
        menu.render(renderer, 640, 480);
        menu.setAnimationsEnabled(false);menu.render(renderer,640,480);
        menu.handle(Action::Down); menu.handle(Action::Accept);
        menu.render(renderer, 640, 480);
        menu.failed(); menu.render(renderer, 640, 480);
        menu.stopping(); menu.render(renderer, 640, 480);
        menu.clearTextures();
        SDL_DestroyRenderer(renderer);
        renderer = SDL_CreateSoftwareRenderer(surface);
        require(renderer != nullptr, "Renderer recreation failed");
        menu.open(); menu.render(renderer, 640, 480);
        for (const auto size:{SDL_Point{320,240},SDL_Point{640,480},SDL_Point{1280,720}}) {
            menu.clearTextures();SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);
            surface=SDL_CreateRGBSurfaceWithFormat(0,size.x,size.y,32,SDL_PIXELFORMAT_ARGB8888);
            require(surface!=nullptr,"Confirmation resize surface failed");
            renderer=SDL_CreateSoftwareRenderer(surface);
            require(renderer!=nullptr,"Confirmation resize renderer failed");
            const QuickOverlayLayout layout(size.x,size.y);
            const auto ok=layout.confirmationButton(0,longestLabel),cancel=layout.confirmationButton(1,longestLabel);
            require(ok.y==cancel.y && ok.h==cancel.h && ok.x+ok.w<cancel.x &&
                    cancel.x+cancel.w<=size.x && ok.y>layout.titleY,
                    "Confirmation buttons must fit side-by-side below the question");
            const auto color=[&](const SDL_Rect& button) {
                SDL_Rect point{button.x+8,button.y+3,1,1};Uint32 pixel=0;
                require(SDL_RenderReadPixels(renderer,&point,SDL_PIXELFORMAT_ARGB8888,&pixel,4)==0,
                        "Confirmation readback failed");return pixel;
            };
            require(ok.w==cancel.w && ok.w==longestLabel+2*UiStyle::padding,"Confirmation widths must follow Cancel, not half the popup");
            menu.openUtilityQuestion("NOTICE","A longer informational notice with several lines. Keep both confirmation buttons visible above the footer at every supported size.","I Understand",8);
            SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);menu.render(renderer,size.x,size.y);
            std::vector<Uint32> noticePixels(size.x*size.y);require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,noticePixels.data(),size.x*4)==0,"Long notice readback failed");
            int focusPixels=0;
            for(int y=0;y<size.y;++y)for(int x=0;x<size.x;++x)if((noticePixels[y*size.x+x]&0xffffff)==0xebebf0){++focusPixels;require(y<size.y-ControlHints::height,"Long notice button overlaps footer");}
            require(focusPixels>20,"Long notice confirmation button disappeared");
            require(menu.handle(Action::Accept)==Request::UtilityBack,"Long notice must default to Cancel");
            confirmPowerOff();SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);menu.render(renderer,size.x,size.y);
            if(const char* preview=SDL_getenv("RETRORUN_PREVIEW_DIR");preview && size.x==640)SDL_SaveBMP(surface,(std::filesystem::path(preview)/"confirmation-compact.bmp").c_str());
            require(color(ok)==0xff121216u && color(cancel)==0xffebebf0u,
                    "Cancel must be the right highlighted button initially");
            menu.handle(Action::Left);menu.render(renderer,size.x,size.y);
            require(color(ok)==0xffebebf0u && color(cancel)==0xff121216u,
                    "Left must focus the OK button");
            menu.handle(Action::Right);menu.render(renderer,size.x,size.y);
            require(color(ok)==0xff121216u && color(cancel)==0xffebebf0u,
                    "Right must restore Cancel focus");
            menu.handle(Action::Back);
            menu.openFirmware("BIOS required\n\nbios_CD_E.bin / bios_CD_U.bin / bios_CD_J.bin\n\n/storage/bios\n\nLaunch anyway?");
            menu.render(renderer,size.x,size.y);
            auto firmwareOk=ok,firmwareCancel=cancel;firmwareOk.y=firmwareCancel.y=size.y-ControlHints::height-8-UiStyle::padding-layout.rowHeight;
            require(firmwareOk.y+firmwareOk.h<size.y-ControlHints::height,"Firmware buttons must stay above the footer");
            require(color(firmwareOk)==0xff121216u && color(firmwareCancel)==0xffebebf0u,"Firmware dialog must use the shared horizontal Cancel default");
            menu.handle(Action::Left);menu.render(renderer,size.x,size.y);
            require(color(firmwareOk)==0xffebebf0u,"Firmware OK focus not visible");
            menu.handle(Action::Back);
            if(size.x==640){
                char* executable=SDL_GetBasePath();const auto locales=std::filesystem::path(executable?executable:".")/"resources/locale";SDL_free(executable);
                require(Messages::select("it",locales),"Italian confirmation catalog unavailable");
                int translatedWidth=0;TTF_SizeUTF8(measureFont,tr("Cancel"),&translatedWidth,nullptr);
                confirmPowerOff();SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);menu.render(renderer,size.x,size.y);
                const auto italianCancel=layout.confirmationButton(1,translatedWidth);
                require(color(italianCancel)==0xffebebf0u,"Confirmation buttons must resize for translated Cancel");
                if(const char* preview=SDL_getenv("RETRORUN_PREVIEW_DIR"))SDL_SaveBMP(surface,(std::filesystem::path(preview)/"confirmation-compact-it.bmp").c_str());
                require(Messages::select("en",locales),"English confirmation restore failed");
            }
            menu.openQuick();SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);menu.render(renderer,size.x,size.y);
            if(const char* preview=SDL_getenv("RETRORUN_PREVIEW_DIR");preview && size.x==640)SDL_SaveBMP(surface,(std::filesystem::path(preview)/"quick-menu-icons.bmp").c_str());
            menu.setBrightness(55);menu.openSettings("en",0);menu.handle(Action::Down);menu.handle(Action::Down);menu.handle(Action::Accept);
            SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);menu.render(renderer,size.x,size.y);
            require(layout.row(1).y+layout.row(1).h<size.y-ControlHints::height,"Display settings overlap footer");
            if(const char* preview=SDL_getenv("RETRORUN_PREVIEW_DIR");preview && size.x==640)SDL_SaveBMP(surface,(std::filesystem::path(preview)/"display.bmp").c_str());
            menu.openSettings("en",8);
            SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);menu.render(renderer,size.x,size.y);
            if(const char* preview=SDL_getenv("RETRORUN_PREVIEW_DIR");preview && size.x==640)SDL_SaveBMP(surface,(std::filesystem::path(preview)/"settings-wide.bmp").c_str());
            menu.openUtility("RETROACHIEVEMENTS",{"First steps","Metroid Fusion","Wario Land 3"});
            TextMotion::beginFrame();SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);menu.render(renderer,size.x,size.y);
            if(size.x==640)require(!TextMotion::pending,"Ordinary popup titles and short rows must fit without scrolling at 640x480");
            if(const char* preview=SDL_getenv("RETRORUN_PREVIEW_DIR");preview && size.x==640)SDL_SaveBMP(surface,(std::filesystem::path(preview)/"achievements-wide.bmp").c_str());
            menu.openDateTime(false,DateFormat::DayMonthYear,{"America/New_York","Europe/Brussels","UTC"},"Europe/Brussels");
            SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);menu.render(renderer,size.x,size.y);
            if(const char* preview=SDL_getenv("RETRORUN_PREVIEW_DIR");preview && size.x==640)SDL_SaveBMP(surface,(std::filesystem::path(preview)/"date-time.bmp").c_str());
            menu.handle(Action::Accept);menu.render(renderer,size.x,size.y);
            menu.handle(Action::Accept);menu.render(renderer,size.x,size.y);
            menu.handle(Action::Back);menu.handle(Action::Right);menu.render(renderer,size.x,size.y);
        }
        menu.openSettings("en",7);
        require(menu.handle(Action::Accept)==Request::ToggleDeviceAudio,"Returning from Audio must retain the Audio settings row");
        menu.openUtility("DIAGNOSTICS",{"Controller test","Audio test","Rumble test"});menu.setUtilitySelection(1);
        require(menu.handle(Action::Accept)==Request::UtilitySelect && menu.utilitySelection()==1,"Diagnostics parent must restore its Audio row");
        menu.shutdown(); menu.shutdown(); // Must finish before TTF_Quit.
        SDL_DestroyRenderer(renderer); SDL_FreeSurface(surface);
        TTF_CloseFont(measureFont);TTF_Quit(); SDL_Quit();
        std::cout << "Options confirmation, restart arguments and resource lifetime passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
