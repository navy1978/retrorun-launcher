#include "AdaptiveBuffer.h"
#include <algorithm>
#include <cmath>
namespace media {
void AdaptiveBuffer::reset(bool enabled){*this=AdaptiveBuffer{};enabled_=enabled;}
void AdaptiveBuffer::event(const MpvEvent& e,double seconds){
 if(!enabled_ || closed_)return;
 if(e.type=="end-file" || e.type=="shutdown"){closed_=true;return;}
 if(e.type=="seek"){seeking_=true;started_=false;position_=-1;progress_=0;stable_=low_=0;return;}
 if(e.type=="playback-restart"){seeking_=false;return;}
 if(e.type!="property-change")return;
 if(e.name=="time-pos" && e.number){
  // core-idle/playback-restart can briefly fire before initial cache pause.
  // Actual advancing playback distinguishes that warm-up from a real underrun.
  const auto delta=*e.number-position_;
  if(position_>=0 && delta>0 && delta<2 && !buffering_ && !paused_ && !seeking_){progress_+=delta;if(progress_>=.25)started_=true;}
  position_=*e.number;
 }else if(e.name=="demuxer-cache-duration"){
  cache_=e.number && *e.number>=0 && *e.number<=3600?*e.number:-1;cacheAt_=seconds;
 }else if(e.name=="pause")paused_=e.boolean.value_or(false);
 else if(e.name=="seeking" && e.boolean.value_or(false)){seeking_=true;started_=false;position_=-1;progress_=0;stable_=low_=0;}

 else if(e.name=="paused-for-cache" && e.boolean){
  const bool value=*e.boolean;
  if(value && !buffering_){if(started_ && !seeking_ && !paused_)resume_=std::min(12,std::max(4,resume_*2));stable_=low_=0;}
  buffering_=value;
 }
}
std::string AdaptiveBuffer::update(double seconds){
 if(!enabled_ || closed_ || !std::isfinite(seconds))return {};
 const auto dt=std::clamp(seconds-last_,0.0,1.0);last_=seconds;
 const bool playing=started_ && !buffering_ && !paused_ && !seeking_;
 const bool known=cache_>=0 && seconds-cacheAt_<=2;
 if(playing){
  // Low cached duration alone never pauses playback or increases the resume
  // delay: live sources often deliver at real-time speed. Only read ahead more.
  low_=known && cache_<2?low_+dt:0;if(low_>=3)boost_=true;
  stable_=!known || cache_>=2?stable_+dt:0;
  if(stable_>=45){resume_=std::max(2,resume_-2);boost_=false;stable_=0;}
 }else low_=0;
 std::string commands;
 if(resume_!=sentResume_){sentResume_=resume_;commands+="{\"command\":[\"set_property\",\"cache-pause-wait\","+std::to_string(resume_)+"]}\n";}
 const int ahead=aheadSeconds();if(ahead!=sentAhead_){sentAhead_=ahead;commands+="{\"command\":[\"set_property\",\"cache-secs\","+std::to_string(ahead)+"]}\n";}
 if(!commands.empty())commands.pop_back();return commands;
}
}
