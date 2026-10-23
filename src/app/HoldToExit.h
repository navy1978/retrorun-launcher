#pragma once
#include <cstdint>
#include <algorithm>

// A hold must start inside the view, after release; one exit per press.
class HoldToExit {
public:
    static constexpr std::uint32_t duration=1000;
    void reset(){armed_=holding_=fired_=false;}
    bool update(bool pressed,std::uint32_t now){
        if(!pressed){armed_=true;holding_=fired_=false;return false;}
        if(!armed_ || fired_)return false;
        if(!holding_){holding_=true;started_=now;}
        if(now-started_<duration)return false;
        fired_=true;return true;
    }
    unsigned progress(std::uint32_t now)const{return holding_?std::min<std::uint32_t>(100,(now-started_)*100/duration):0;}
private:
    std::uint32_t started_=0;
    bool armed_=false,holding_=false,fired_=false;
};
