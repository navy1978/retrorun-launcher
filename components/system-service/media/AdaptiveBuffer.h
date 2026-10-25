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
 int aheadSeconds()const{return std::min(30,std::max(boost_?16:10,resume_*2+4));}
private:
 bool enabled_=false,started_=false,buffering_=false,paused_=false,seeking_=false,closed_=false,boost_=false;
 int resume_=2,sentResume_=2,sentAhead_=10;
 double last_=0,stable_=0,low_=0,cache_=-1,cacheAt_=-10,position_=-1,progress_=0;
};
}
