#pragma once
#include <filesystem>

// Optional native backlight control. UI sees percentages, never sysfs paths.
// Read only on entry/action; no polling, subprocess or resident worker.
class BrightnessService {
public:
    void initialize(const std::filesystem::path& root = {}, const std::filesystem::path& persistence = {});
    bool supported() const { return maximum_ != 0; }
    int percent() const;
    int setPercent(int value); // 5..100; returns actual hardware percentage.
private:
    std::filesystem::path brightness_,persistence_;
    unsigned maximum_=0;
};
