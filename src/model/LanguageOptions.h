#pragma once
#include <array>
struct LauncherLanguage { const char* id; const char* name; };
inline constexpr std::array<LauncherLanguage,2> launcherLanguages{{{"en","English"},{"it","Italiano"}}};
