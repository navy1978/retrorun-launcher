#pragma once
#include <filesystem>

struct LauncherSettings {
    bool systemAnimations = false;
    static LauncherSettings load(const std::filesystem::path& path, bool defaultAnimations = false);
    // Preserve other XML settings; replace the file atomically on success.
    void save(const std::filesystem::path& path) const;
};
