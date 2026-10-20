#pragma once
#include "PosixProcess.h"
#include <optional>

struct FirmwareWarning {
    bool required=false;
    std::filesystem::path directory;
    std::string expected;
};
// Uses the actual resolved core and effective -d directory. No startup scan,
// dlopen, BIOS download or UI dependency. Unknown/user cores are not guessed.
std::optional<FirmwareWarning> checkFirmware(const LaunchRequest& request,const std::string& system);
