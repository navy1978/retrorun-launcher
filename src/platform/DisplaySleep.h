#pragma once
#include <filesystem>

// Optional backlight power control. No polling or shell commands; called only
// at startup, sleep and wake. An explicit root allows isolated backend tests.
class DisplaySleep {
public:
    ~DisplaySleep() { resume(); }
    void initialize(const std::filesystem::path& root = {});
    bool supported() const { return !power_.empty(); }
    bool suspend();
    bool resume();
    bool recover();
private:
    std::filesystem::path power_,brightness_;
    unsigned oldPower_=0,oldBrightness_=0;
    bool suspended_=false,haveBrightness_=false;
};
