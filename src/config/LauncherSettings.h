#pragma once
#include <filesystem>
#include <string>

struct LauncherSettings {
    bool systemAnimations = false;
    std::string language = "en";
    static LauncherSettings load(const std::filesystem::path& path, bool defaultAnimations = false);
    // Preserve other XML settings; replace the file atomically on success.
    void save(const std::filesystem::path& path) const;
};
