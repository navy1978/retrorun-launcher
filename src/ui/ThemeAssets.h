#pragma once
#include <SDL.h>
#include <filesystem>

// Asset root for the built-in theme. Resolve at initialization/cache creation,
// never per frame. A future theme selector can supply a different theme root.
inline std::filesystem::path defaultThemeDirectory()
{
    char* base=SDL_GetBasePath();
    const std::filesystem::path executable=base ? base : ".";
    SDL_free(base);
    for (const auto& directory : {executable/"resources/themes/default",executable/"../resources/themes/default",
            std::filesystem::path("/usr/share/retrorun-launcher/themes/default")}) {
        std::error_code error;
        if (std::filesystem::is_directory(directory,error)) return directory;
    }
    return {};
}
