#pragma once
#include <filesystem>
#include "model/ThemeOptions.h"
#include "model/DateTimeOptions.h"
#include <string>

struct LauncherSettings {
    bool systemAnimations = false;
    std::string language = "en";
    std::string gameStorage="sd1",biosStorage="auto",approvedReadOnlyCards;
    bool showMetadata = true;
    bool systemNames = false;
    CoverStyle coverStyle = CoverStyle::Flat;
    SystemTransition systemTransition = SystemTransition::Slide;
    unsigned sleepMinutes = 3;
    bool uiSounds = false;
    bool notificationVibration = true;
    bool clock24Hour = true;
    DateFormat dateFormat = DateFormat::YearMonthDay;
    std::string nativeTheme="default";
    AnimationLevel animationLevel=AnimationLevel::Full;
    bool uiAnimations = true; // Selected technical artwork only.
    bool manualsOnline=true;
    std::string manualsPreferredLanguage,manualsFallbackLanguage="en";
    unsigned manualsLegalNoticeVersion=0;
    unsigned archiveNoticeVersion=0;
    static LauncherSettings load(const std::filesystem::path& path, bool defaultAnimations = false);
    // Preserve other XML settings; replace the file atomically on success.
    void save(const std::filesystem::path& path) const;
};
