#include "config/LauncherSettings.h"
#include <pugixml.hpp>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>

static void require(bool condition,const char* message) {
    if (!condition) throw std::runtime_error(message);
}
int main() {
    namespace fs=std::filesystem;
    const auto directory=fs::temp_directory_path()/("retrorun-settings-"+std::to_string(getpid()));
    struct Cleanup { fs::path path; ~Cleanup(){std::error_code e;fs::remove_all(path,e);} } cleanup{directory};
    try {
        const auto path=directory/"config/launcher.xml";
        require(!LauncherSettings::load(path).highContrast(),"Neon Red uses its standard contrast on fresh installs");
        require(LauncherSettings::load(path).language=="en","Missing settings must default to English");
        require(LauncherSettings::load(path).animationLevel==AnimationLevel::Full,"New installations must default to Full animations");
        require(LauncherSettings::load(path).uiAnimations,"Artwork animations must default ON");
        require(!LauncherSettings::load(path).systemAnimations,"Default must allow static idle");
        require(LauncherSettings::load(path).nativeThemeId()=="default","New installations must use Neon Red");
        require(LauncherSettings::load(path).coverStyle==CoverStyle::Case,"New installations must use Case artwork");
        require(LauncherSettings::load(path).uiSounds,"UI audio must default ON");
        require(LauncherSettings::load(path).navigationHints,"Navigation footer must default ON");
        require(!LauncherSettings::load(path).screenScraperCovers,"Libretro must be the default cover provider");
        auto music=LauncherSettings::load(path);
        require(music.backgroundMusic && music.musicVolume==90 && music.effectsVolume==10 && music.preferUserMusic && !music.explorationMusic,
                "Unexpected background music defaults");
        music.backgroundMusic=false;music.musicVolume=45;music.effectsVolume=0;music.preferUserMusic=false;music.explorationMusic=true;
        music.hiddenTabs=5;
        music.navigationHints=false;music.themeTracks={{"default","exploration-theme"},{"custom","night"}};
        music.save(path);
        music=LauncherSettings::load(path);
        require(!music.backgroundMusic && music.musicVolume==45 && music.effectsVolume==0 && !music.preferUserMusic && music.explorationMusic,
                "Music preferences did not round-trip");
        require(music.hiddenTabs==5,"Tab visibility did not persist");
        require(!music.navigationHints && music.themeTracks.at("custom")=="night" &&
                music.themeTracks.at("default")=="exploration-theme","Footer or per-theme tracks did not persist");
        require(LauncherSettings::load(directory/"missing.xml",true).systemAnimations,"Missing file must use requested fallback");
        LauncherSettings{false}.save(path,"pipboy");
        require(LauncherSettings::loadFrontendTheme(path)=="pipboy","Independent FE theme must persist");
        LauncherSettings{false}.save(path);
        require(LauncherSettings::loadFrontendTheme(path)=="pipboy","Other saves must preserve FE theme");
        LauncherSettings{false}.save(path,"follow");
        require(LauncherSettings::loadFrontendTheme(path)=="follow","FE must allow following launcher again");
        LauncherSettings{false}.save(path,{},"crt");require(LauncherSettings::loadScreenEffect(path)=="crt","CRT preference must persist");
        LauncherSettings{false}.save(path);require(LauncherSettings::loadScreenEffect(path)=="crt","Other saves must preserve effects");
        LauncherSettings{false}.save(path,{},"off");
        require(LauncherSettings::loadFontSize(path)=="normal","Missing font-size preference must default to Normal");
        LauncherSettings{false}.save(path,{},{},"bigger");require(LauncherSettings::loadFontSize(path)=="bigger","Bigger preference was not saved");
        LauncherSettings{false}.save(path);require(LauncherSettings::loadFontSize(path)=="bigger","Unrelated save changed typography");
        LauncherSettings{false}.save(path,{},{},"normal");
        bool badFrontend=false;try{LauncherSettings{false}.save(path,"../invalid");}catch(...){badFrontend=true;}
        require(badFrontend && LauncherSettings::loadFrontendTheme(path)=="follow","Invalid FE theme must not alter settings");
        require(!LauncherSettings::load(path,true).systemAnimations,"Saved OFF must override environment fallback");
        { std::ofstream out(path);out << "<launcher><future keep='yes'>retained</future><systemAnimations>false</systemAnimations></launcher>"; }
        LauncherSettings{true}.save(path);
        require(LauncherSettings::load(path).systemAnimations,"Enabled state did not survive reload");
        auto translated=LauncherSettings::load(path); translated.language="it"; translated.save(path);
        require(LauncherSettings::load(path).language=="it","Language choice did not survive reload");
        translated.systemAnimations=false;translated.showMetadata=false;translated.systemTransition=SystemTransition::Fade;translated.sleepMinutes=5;translated.uiSounds=true; translated.save(path);
        translated.uiAnimations=false;translated.save(path);
        require(!LauncherSettings::load(path).uiAnimations,"Artwork OFF did not persist independently");
        translated.uiAnimations=true;translated.save(path);
        require(LauncherSettings::load(path).uiAnimations,"Artwork ON did not persist independently");
        translated.screenScraperCovers=true;
        translated.manualsOnline=false;translated.manualsPreferredLanguage="it";translated.manualsFallbackLanguage="en";translated.manualsLegalNoticeVersion=1;translated.save(path);
        require(LauncherSettings::load(path).screenScraperCovers,"Cover provider did not persist");
        const auto manuals=LauncherSettings::load(path);require(!manuals.manualsOnline && manuals.manualsPreferredLanguage=="it" && manuals.manualsFallbackLanguage=="en" && manuals.manualsLegalNoticeVersion==1,"Manual preferences/notice did not persist");
        require(LauncherSettings::load(path).archiveNoticeVersion==0,"Archive notice must default to unacknowledged");
        translated.archiveNoticeVersion=1;translated.save(path);
        require(LauncherSettings::load(path).archiveNoticeVersion==1 && LauncherSettings::load(path).manualsLegalNoticeVersion==1,"Archive notice did not persist independently");
        for(auto level:{AnimationLevel::Full,AnimationLevel::Reduced,AnimationLevel::Off}){translated.animationLevel=level;translated.save(path);require(LauncherSettings::load(path).animationLevel==level,"Animation mode did not persist");}
        auto theme=LauncherSettings::load(path);
        require(!theme.showMetadata && theme.systemTransition==SystemTransition::Fade && theme.sleepMinutes==5,"Theme settings did not persist");
        require(theme.uiSounds,"UI sounds preference did not persist");
        theme.systemTransition=SystemTransition::Rotate;theme.save(path);
        require(LauncherSettings::load(path).systemTransition==SystemTransition::Rotate,"Rotate did not survive reload");
        theme.systemNames=true;theme.save(path);
        require(LauncherSettings::load(path).systemNames,"System name presentation did not persist");
        theme.systemNames=false;theme.save(path);
        require(!LauncherSettings::load(path).systemNames,"System logo presentation did not persist");
        theme.coverStyle=CoverStyle::Case;theme.save(path);
        require(LauncherSettings::load(path).coverStyle==CoverStyle::Case,"Case style did not persist");
        theme.nativeTheme="high-contrast";theme.save(path);
        require(LauncherSettings::load(path).nativeThemeId()=="default" && LauncherSettings::load(path).highContrast(),"Native theme selection did not persist");
        auto invalidTheme=theme;invalidTheme.nativeTheme="../escape";bool rejectedTheme=false;
        try{invalidTheme.save(path);}catch(...){rejectedTheme=true;}
        require(rejectedTheme && LauncherSettings::load(path).nativeThemeId()=="default" && LauncherSettings::load(path).highContrast(),"Invalid theme must not overwrite saved settings");
        theme.coverStyle=CoverStyle::Flat;theme.save(path);
        require(LauncherSettings::load(path).coverStyle==CoverStyle::Flat,"Flat style did not persist");
        theme.clock24Hour=false;theme.dateFormat=DateFormat::DayMonthYear;theme.save(path);
        require(!LauncherSettings::load(path).clock24Hour && LauncherSettings::load(path).dateFormat==DateFormat::DayMonthYear,"Date/time preferences did not survive reload");
        theme.notificationVibration=false;theme.save(path);
        require(!LauncherSettings::load(path).notificationVibration,"Notification vibration OFF did not persist");
        require(LauncherSettings::load(path).language=="it","Animation setting overwrote language");
        translated.language="../it";
        bool badLanguage=false;
        try { translated.save(path); } catch(const std::exception&) { badLanguage=true; }
        require(badLanguage && LauncherSettings::load(path).language=="it","Invalid language damaged settings");
        pugi::xml_document document;require(document.load_file(path.c_str()),"Saved XML invalid");
        require(std::string(document.child("launcher").child("future").child_value())=="retained" &&
                document.child("launcher").child("future").attribute("keep").as_bool(),"Other settings lost");
        for(const char* id:{"default","neon-green","neon-blue"}){
            auto accessible=LauncherSettings::load(path);accessible.setNativeTheme(id);accessible.setHighContrast(true);accessible.save(path);
            const auto restored=LauncherSettings::load(path);
            require(restored.nativeThemeId()==id && restored.highContrast(),"Contrast must persist independently for every Neon color");
            auto standard=restored;standard.setHighContrast(false);standard.save(path);
            require(LauncherSettings::load(path).nativeThemeId()==id && !LauncherSettings::load(path).highContrast(),"Disabling contrast must preserve selected color");
        }
        {std::ofstream out(path);out<<"<launcher><nativeTheme>high-contrast</nativeTheme></launcher>";}
        require(LauncherSettings::load(path).nativeThemeId()=="default" && LauncherSettings::load(path).highContrast(),"Legacy contrast migration");
        {std::ofstream out(path);out<<"<launcher><nativeTheme>art-book-water-native</nativeTheme></launcher>";}
        require(LauncherSettings::load(path).nativeThemeId()=="default","Retired adapter migration");
        { std::ofstream out(path);out << "broken XML"; }
        bool rejected=false;
        try {LauncherSettings{false}.save(path);}catch(const std::exception&){rejected=true;}
        require(rejected,"Invalid existing settings must not be overwritten");
        std::ifstream in(path);std::string bytes((std::istreambuf_iterator<char>(in)),{});
        require(bytes=="broken XML","Failed save destroyed existing file");
        { std::ofstream out(path);out << "<launcher><systemAnimations>invalid</systemAnimations></launcher>"; }
        rejected=false;try{LauncherSettings::load(path);}catch(const std::exception&){rejected=true;}
        require(rejected,"Invalid setting must not silently enable effects");
        std::cout << "Settings reload, precedence, preserved XML and failed-write protection passed\n";
    }catch(const std::exception& error){std::cerr << error.what() << '\n';return 1;}
}
