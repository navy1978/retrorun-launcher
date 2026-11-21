#pragma once
#include <array>
#include <algorithm>
#include <string_view>

enum class AnimationLevel { Full, Reduced, Off };
inline constexpr std::array<std::string_view,3> animationLevelNames{"full","reduced","off"};

enum class SystemTransition { None, Slide, Fade, Rotate };
inline constexpr std::array<std::string_view,4> systemTransitionNames{"none","slide","fade","rotate"};
inline constexpr std::array<unsigned,4> displaySleepMinutes{0,1,3,5};

enum class CoverStyle { Flat, Case };
inline constexpr std::array<std::string_view,2> coverStyleNames{"flat","case"};

inline bool validNativeThemeId(std::string_view id){
    return !id.empty() && id.size()<=64 && std::all_of(id.begin(),id.end(),[](unsigned char c){return (c>='a' && c<='z') || (c>='0' && c<='9') || c=='-' || c=='_';});
}

inline constexpr std::array<std::string_view,9> frontendThemeIds{"follow","default","neon-blue","neon-green","amber","gameboy","outrun","pipboy","black-white"};
inline bool validFrontendTheme(std::string_view id){return std::find(frontendThemeIds.begin(),frontendThemeIds.end(),id)!=frontendThemeIds.end();}
// Fixed palettes shared with the in-game frontend.
inline const char* frontendOsdTheme(std::string_view nativeTheme){
    return nativeTheme=="black-white"?"black-white":nativeTheme=="neon-blue"?"retrorun-blue":nativeTheme=="neon-green"?"retrorun-green":nativeTheme=="amber"?"amber":nativeTheme=="gameboy"?"gameboy":nativeTheme=="outrun"?"outrun":nativeTheme=="pipboy"?"pipboy":"retrorun";
}
