#pragma once
#include <cstdint>

class IdleTimer {
public:
    void reset(std::uint32_t now) { activity_=now; }
    bool due(std::uint32_t now,unsigned minutes) const {
        const auto elapsed=now-activity_;
        // A job may refresh activity after this frame captured now. Do not
        // mistake that small negative interval for 49 days of inactivity.
        return minutes>0 && elapsed<0x80000000u && elapsed>=minutes*60000u;
    }
private:
    std::uint32_t activity_=0;
};
