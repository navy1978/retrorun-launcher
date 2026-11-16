#pragma once
#include "MpvEvent.h"
#include <string>
#include <algorithm>
namespace media {
// Session-local feedback controller: quick start, stronger recovery after real
// underruns, slow decay after stable playback. No HTTP, SDL, files or threads.
class AdaptiveBuffer {
public:
 void reset(bool enabled);
 void event(const MpvEvent& event,double seconds);
 std::string update(double seconds);
 int resumeSeconds()const{return resume_;}
 int aheadSeconds()const{return std::min(30,std::max(boost_?20:10,resume_*2+4));}
private:
 bool falling_=false;
 bool enabled_=false,started_=false,buffering_=false,paused_=false,seeking_=false,closed_=false,boost_=false;
 int resume_=2,sentResume_=2,sentAhead_=10,sentBytes_=100663296;
 // Throughput is bytes/s; stream bitrates arrive in bits/s. Scalar telemetry
 // only: no extra cache, packet copies, network reads or per-sample allocation.
 double last_=0,stable_=0,low_=0,cache_=-1,cacheAt_=-10,position_=-1,progress_=0;
 double rate_=-1,rateAt_=-10,audio_=-1,audioAt_=-10,video_=-1,videoAt_=-10;
 double sampleAt_=-10,ratio_=-1,previousCache_=-1,clockGuardUntil_=0;
};
}
