#pragma once
#include "DeviceStatus.h"
#include <cstdint>
#include <optional>

// No thread or shell commands. The application calls poll only while awake.
class BatteryMonitor {
public:
    void initialize(std::uint32_t now, const std::filesystem::path& batteryRoot = {},
                    const std::filesystem::path& checkpoint = {});
    std::optional<unsigned> poll(std::uint32_t now);
private:
    void save() const;
    std::filesystem::path batteryRoot_,checkpoint_;
    unsigned notified_=0;
    std::uint32_t sampled_=0;
    bool first_=true;
};
