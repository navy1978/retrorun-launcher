#pragma once
#include <filesystem>
#include "model/ThemeOptions.h"
#include "model/DateTimeOptions.h"
#include <string>
#include <map>

struct LauncherSettings {
    bool systemAnimations = false;
    std::string language = "en";
    std::string gameStorage="sd1",biosStorage="auto",approvedReadOnlyCards;
    bool showMetadata = true;
    bool navigationHints = true;
    bool backgroundGradient = true;
    bool systemNames = false;
    unsigned hiddenTabs = 0;
    CoverStyle coverStyle = CoverStyle::Case;
    SystemTransition systemTransition = SystemTransition::Slide;
    unsigned sleepMinutes = 3;
    bool uiSounds = true;
    bool swapMenuAB = false;
    bool backgroundMusic = true;
    int musicVolume = 90;
    static constexpr int defaultEffectsVolume = 10;
    int effectsVolume = defaultEffectsVolume;
    bool preferUserMusic = true;
    bool explorationMusic = false;
    std::map<std::string,std::string> themeTracks;
    bool notificationVibration = true;
    bool clock24Hour = true;
    DateFormat dateFormat = DateFormat::YearMonthDay;
    // High contrast attivo di default: testo bianco su fondo quasi nero,
    // righe e separatori piu' marcati. Il tema scelto dall'utente ha sempre
    // la precedenza perche' viene letto da launcher.xml all'avvio.
    std::string nativeTheme="default";
    // Keep the shared settings object layout unchanged. The suffix is an internal
    // representation; XML persists the base theme and accessibility flag separately.
    bool highContrast() const {const std::string suffix="-high-contrast";return nativeTheme.size()>suffix.size() && nativeTheme.compare(nativeTheme.size()-suffix.size(),suffix.size(),suffix)==0;}
    std::string nativeThemeId() const {return highContrast()?nativeTheme.substr(0,nativeTheme.size()-14):nativeTheme;}
    void setHighContrast(bool enabled) {nativeTheme=nativeThemeId()+(enabled?"-high-contrast":"");}
    void setNativeTheme(const std::string& id) {const bool contrast=highContrast();nativeTheme=id;setHighContrast(contrast);}
    AnimationLevel animationLevel=AnimationLevel::Full;
    bool uiAnimations = true; // Selected technical artwork only.
    bool screenScraperCovers=false;
    bool manualsOnline=true;
    std::string manualsPreferredLanguage,manualsFallbackLanguage="en";
    unsigned manualsLegalNoticeVersion=0;
    unsigned archiveNoticeVersion=0;
    static LauncherSettings load(const std::filesystem::path& path, bool defaultAnimations = false);
    // Preserve other XML settings; replace the file atomically on success.
    void save(const std::filesystem::path& path) const;
    void save(const std::filesystem::path& path,const std::string& frontendTheme,const std::string& screenEffect={}) const;
    void save(const std::filesystem::path& path,const std::string& frontendTheme,const std::string& screenEffect,const std::string& fontSize) const;
    static std::string loadFontSize(const std::filesystem::path& path);
    static std::string loadScreenEffect(const std::filesystem::path& path);
    static std::string loadFrontendTheme(const std::filesystem::path& path);
};
