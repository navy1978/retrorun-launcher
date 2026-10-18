#pragma once
#include <string>

struct DeviceStatus {
    int batteryPercent = -1;
    bool charging = false;
    std::string wifiAddress;
};

// Called at a low frequency, never from rendering. No subprocess/network request.
DeviceStatus readDeviceStatus();
