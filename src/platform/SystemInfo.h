#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include "model/DateTimeOptions.h"

// Read only when the user opens Info, never from the rendering loop.
std::vector<std::string> readSystemInformation(const std::filesystem::path& componentDirectory);

// Structured dynamic values; sampled only while Quick Info is visible.
struct QuickInfoStatus {
    int batteryPercent = -1;
    bool charging = false;
    std::string ipAddress;
    std::string localTime;
    std::string localDate;
};
QuickInfoStatus readQuickInfoStatus(bool clock24Hour=true,DateFormat dateFormat=DateFormat::YearMonthDay);
