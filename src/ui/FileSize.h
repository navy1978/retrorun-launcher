#pragma once

#include <cstdint>
#include <iomanip>
#include <sstream>
#include <string>

inline std::string formatFileSize(std::uintmax_t bytes)
{
    constexpr const char* units[] = {"B", "KiB", "MiB", "GiB", "TiB", "PiB", "EiB"};
    unsigned unit = 0;
    double value = static_cast<double>(bytes);
    while (value >= 1024 && unit + 1 < sizeof(units) / sizeof(*units)) {
        value /= 1024;
        ++unit;
    }

    std::ostringstream text;
    if (unit == 0) text << bytes;
    else text << std::fixed << std::setprecision(value < 100 ? 1 : 0) << value;
    text << ' ' << units[unit];
    return text.str();
}
