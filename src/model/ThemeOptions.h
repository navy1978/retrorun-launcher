#pragma once
#include <array>
#include <string_view>

enum class SystemTransition { None, Slide, Fade };
inline constexpr std::array<std::string_view,3> systemTransitionNames{"none","slide","fade"};
inline constexpr std::array<unsigned,4> displaySleepMinutes{0,1,3,5};

enum class CoverStyle { Flat, Case };
inline constexpr std::array<std::string_view,2> coverStyleNames{"flat","case"};
