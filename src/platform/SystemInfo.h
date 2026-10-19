#pragma once
#include <filesystem>
#include <string>
#include <vector>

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
QuickInfoStatus readQuickInfoStatus();
