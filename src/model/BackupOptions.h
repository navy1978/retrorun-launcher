#pragma once
#include <array>
#include <cstdint>
struct BackupCategory {const char* id;const char* label;bool selected;};
inline constexpr std::array<BackupCategory,6> backupCategories{{
 {"saves","Saves",true},{"states","Save States",true},
 {"runtime","RetroRun Settings",true},{"launcher","Launcher Settings",true},
 {"screenshots","Screenshots",false},{"bios","BIOS",false}
}};
