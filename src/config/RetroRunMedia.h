#pragma once
#include "model/System.h"
#include <filesystem>
#include <vector>

// Verified retrorun_screenshot_folder setting; resolve relative values against
// the runtime working directory. Called only when opening/refreshing the gallery.
std::vector<std::filesystem::path> screenshotDirectories(const std::vector<System>& systems,
    const std::filesystem::path& configDirectory);
