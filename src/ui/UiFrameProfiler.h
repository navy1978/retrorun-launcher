#pragma once
#include <SDL.h>
#include <array>
#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <cstring>

// Optional, disabled by default. Fixed rolling storage and one aggregate report
// per five active seconds; samples are rendered-frame work, not idle-time FPS.
class UiFrameProfiler {
public:
    UiFrameProfiler(){const auto* value=std::getenv("RETRORUN_UI_PROFILE");enabled_=value && !std::strcmp(value,"1");}
    ~UiFrameProfiler(){if(enabled_ && count_)report();}
    void beginUpdate(){if(enabled_)updateAt_=SDL_GetPerformanceCounter();}
    void endUpdate(){if(enabled_)updateMs_=ms(SDL_GetPerformanceCounter()-updateAt_);}
    void beginDraw(){if(enabled_)drawAt_=SDL_GetPerformanceCounter();}
    void beforePresent(){if(enabled_){presentAt_=SDL_GetPerformanceCounter();drawMs_=ms(presentAt_-drawAt_);}}
    void presented(){if(!enabled_)return;
        const double present=ms(SDL_GetPerformanceCounter()-presentAt_);
        samples_[next_]={updateMs_,drawMs_,present};next_=(next_+1)%samples_.size();count_=std::min(count_+1,samples_.size());
        const auto now=SDL_GetTicks();if(now-lastReport_>=5000){report();lastReport_=now;count_=next_=0;}
    }
private:
    struct Sample{double update=0,draw=0,present=0;};
    static double ms(Uint64 ticks){return ticks*1000.0/SDL_GetPerformanceFrequency();}
    void report(){
        std::array<double,256> totals{};double update=0,draw=0,present=0;
        for(std::size_t i=0;i<count_;++i){const auto& s=samples_[i];update+=s.update;draw+=s.draw;present+=s.present;totals[i]=s.update+s.draw+s.present;}
        std::sort(totals.begin(),totals.begin()+count_);const auto p95=std::min(count_-1,(count_*95+99)/100-1);
        std::fprintf(stderr,"UI_PROFILE frames=%zu update_avg_ms=%.3f draw_avg_ms=%.3f present_avg_ms=%.3f work_avg_ms=%.3f work_p95_ms=%.3f\n",count_,update/count_,draw/count_,present/count_,(update+draw+present)/count_,totals[p95]);
    }
    bool enabled_=false;Uint64 updateAt_=0,drawAt_=0,presentAt_=0;Uint32 lastReport_=0;
    double updateMs_=0,drawMs_=0;std::array<Sample,256> samples_{};std::size_t count_=0,next_=0;
};
