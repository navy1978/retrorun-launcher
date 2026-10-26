#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include "model/LanguageOptions.h"

// GNU gettext singular-message catalogs. English IDs are the safe fallback.
// Loaded only at startup/language selection; lookup allocates nothing.
namespace Messages {
using Language = LauncherLanguage;
const std::vector<Language>& languages();
bool select(const std::string& language, const std::filesystem::path& localeDirectory);
const char* translate(const char* message);
const std::string& language();
}

inline const char* tr(const char* message) { return Messages::translate(message); }
