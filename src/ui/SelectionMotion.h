#pragma once
#include "model/ThemeOptions.h"
#include <SDL.h>
#include <algorithm>
#include <cmath>

// Same wrap-safe monotonic millisecond clock as TextMotion. Durations are all
// below half the Uint32 period; dropped frames advance directly to elapsed time.
class SelectionMotion {
public:
    void setLevel(AnimationLevel level){level_=level;reset();}
    void reset(){primed_=false;rowPrimed_=false;rowMoving_=false;}
    void selected(Uint32 now){
        rapid_=primed_ && now-selectedAt_<100;
        selectedAt_=now;primed_=true;
        if(rapid_)rowMoving_=false;
    }
    bool quiet(Uint32 now)const{return !rapid_ || now-selectedAt_>=180;}
    bool enabled()const{return level_!=AnimationLevel::Off;}
    bool full()const{return level_==AnimationLevel::Full;}
    void row(float y,int first,int height,Uint32 now){
        if(!rowPrimed_){from_=target_=y;first_=first;height_=height;rowPrimed_=true;return;}
        if(target_==y && first_==first && height_==height)return;
        const float current=position(now);
        rowMoving_=enabled() && quiet(now) && first_==first && height_==height && std::abs(y-target_)<=height*1.6f;
        from_=rowMoving_?current:y;target_=y;rowAt_=now;first_=first;height_=height;
    }
    float position(Uint32 now)const{const float t=std::min(1.f,(now-rowAt_)/110.f),left=1-t;return rowMoving_?from_+(target_-from_)*(1-left*left*left):target_;}
    bool rowMoving(Uint32 now)const{return rowMoving_ && now-rowAt_<110;}
    float sweep(Uint32 now)const{
        if(!primed_ || !full() || !quiet(now) || now-selectedAt_<1500)return -1;
        const auto phase=(now-selectedAt_-1500)%4000;return phase<600?phase/600.f:-1;
    }
    Uint32 nextSweep(Uint32 now)const{
        if(!primed_ || !full())return 0;
        const auto elapsed=now-selectedAt_;if(elapsed<1500)return 1500-elapsed;
        const auto phase=(elapsed-1500)%4000;return phase<600?16:4000-phase;
    }
    static float ease(Uint32 now,Uint32 start,Uint32 duration){const float t=std::min(1.f,(now-start)/float(duration)),left=1-t;return 1-left*left*left;}
private:
    AnimationLevel level_=AnimationLevel::Full;
    bool primed_=false,rapid_=false,rowPrimed_=false,rowMoving_=false;
    Uint32 selectedAt_=0,rowAt_=0;
    float from_=0,target_=0;int first_=0,height_=0;
};
