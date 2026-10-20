#pragma once
#include <filesystem>
#include "model/ThemeOptions.h"
#include <string>

struct LauncherSettings {
    bool systemAnimations = false;
    std::string language = "en";
    bool showMetadata = true;
    SystemTransition systemTransition = SystemTransition::Slide;
    unsigned sleepMinutes = 3;
    bool uiSounds = false;
    bool notificationVibration = true;
    static LauncherSettings load(const std::filesystem::path& path, bool defaultAnimations = false);
    // Preserve other XML settings; replace the file atomically on success.
    void save(const std::filesystem::path& path) const;
};
