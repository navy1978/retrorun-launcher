#pragma once
#include <cstdint>

// The initial press uses the existing SDL handler. Only navigation repeats;
// A/B/actions can never auto-launch a game or confirm a dialog.
class NavigationRepeat {
public:
    enum Control : unsigned { Up=1, Down=2, Previous=4, Next=8, Left=16, Right=32 };
    unsigned update(unsigned held,std::uint32_t now,bool quick=false) {
        if(held!=held_){held_=held;at_=now;repeating_=false;return 0;}
        if(!held || (held&(held-1)))return 0;
        if(now-at_<(repeating_?(quick?70u:110u):(quick?220u:350u)))return 0;
        at_=now;repeating_=true;return held;
    }
    void reset(){held_=0;repeating_=false;}
private:
    unsigned held_=0;
    std::uint32_t at_=0;
    bool repeating_=false;
};
