#pragma once
#include <cstdint>

// Shared by read-only utility viewers and Logs. Immediate first page, then
// bounded repeats; simultaneous triggers cancel rather than choosing a side.
class PageRepeat {
public:
    int set(bool up,bool down,std::uint32_t now){
        const int direction=up!=down?(up?-1:1):0;
        if(direction==direction_)return 0;
        direction_=direction;at_=now;repeating_=false;return direction;
    }
    int update(std::uint32_t now){
        if(!direction_ || now-at_<(repeating_?120u:350u))return 0;
        at_=now;repeating_=true;return direction_;
    }
    void reset(){direction_=0;repeating_=false;}
private:
    int direction_=0;std::uint32_t at_=0;bool repeating_=false;
};
