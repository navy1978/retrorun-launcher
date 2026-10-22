#pragma once
#include <SDL.h>
#include <algorithm>

// Visible text requests its next frame. Static text leaves the UI event-driven.
namespace TextMotion {
inline bool pending=false;
inline Uint32 deadline=0;
inline void beginFrame(){pending=false;}
inline void request(Uint32 now,Uint32 delay){
    const auto due=now+std::max<Uint32>(1,delay);
    if(!pending || static_cast<Sint32>(due-deadline)<0)deadline=due;
    pending=true;
}
inline bool due(Uint32 now){return pending && SDL_TICKS_PASSED(now,deadline);}
inline int waitTimeout(Uint32 now){return !pending?100:due(now)?0:std::min<Uint32>(100,deadline-now);}
struct Position {int offset;Uint32 delay;};
inline Position position(int overflow,Uint32 elapsed,unsigned speed=28){
    if(overflow<=0)return {0,0};
    constexpr Uint32 pause=1400;
    const Uint32 travel=std::max<Uint32>(1,(static_cast<Uint64>(overflow)*1000+speed-1)/speed);
    const Uint64 phase=elapsed%(2ULL*(pause+travel));
    if(phase<pause)return {0,static_cast<Uint32>(pause-phase)};
    if(phase<pause+travel)return {std::min(overflow,static_cast<int>((phase-pause)*speed/1000)),33};
    if(phase<2ULL*pause+travel)return {overflow,static_cast<Uint32>(2ULL*pause+travel-phase)};
    return {std::max(0,overflow-static_cast<int>((phase-2ULL*pause-travel)*speed/1000)),33};
}
}
