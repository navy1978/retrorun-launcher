#pragma once
#include <string>
#include <filesystem>

struct BatteryStatus {
    enum class Power { Unknown, Discharging, Charging, External };
    int percent = -1;
    Power power = Power::Unknown;
};

// Optional root is used for isolated backend tests. macOS has no battery backend yet.
BatteryStatus readBatteryStatus(const std::filesystem::path& root = {});

struct DeviceStatus {
    int batteryPercent = -1;
    bool charging = false;
    std::string wifiAddress;
};

// Called at a low frequency, never from rendering. No subprocess/network request.
DeviceStatus readDeviceStatus();
