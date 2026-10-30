#pragma once
#include <array>
struct LauncherLanguage { const char* id; const char* name; };
inline constexpr std::array<LauncherLanguage,7> launcherLanguages{{{"en","English"},{"it","Italiano"},{"es","Español"},{"fr","Français"},{"nl","Nederlands"},{"de","Deutsch"},{"pt","Português"}}};
