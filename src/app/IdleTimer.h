#pragma once
#include <cstdint>

class IdleTimer {
public:
    void reset(std::uint32_t now) { activity_=now; }
    bool due(std::uint32_t now,unsigned minutes) const {
        return minutes>0 && now-activity_>=minutes*60000u;
    }
private:
    std::uint32_t activity_=0;
};
