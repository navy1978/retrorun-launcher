#include "AdaptiveBuffer.h"
#include <algorithm>
#include <cmath>
namespace media {
void AdaptiveBuffer::reset(bool enabled){*this=AdaptiveBuffer{};enabled_=enabled;}
void AdaptiveBuffer::event(const MpvEvent& e,double seconds){
 if(!enabled_ || closed_ || !std::isfinite(seconds))return;
 if(e.type=="end-file" || e.type=="shutdown"){closed_=true;return;}
 if(e.type=="seek"){seeking_=true;started_=false;position_=-1;progress_=0;stable_=low_=0;return;}
 if(e.type=="playback-restart"){seeking_=false;return;}
 if(e.type!="property-change")return;
 if(e.name=="time-pos" && e.number && std::isfinite(*e.number)){
  // core-idle/playback-restart can briefly fire before initial cache pause.
  // Actual advancing playback distinguishes that warm-up from a real underrun.
  const auto delta=*e.number-position_;
  if(position_>=0 && delta>0 && delta<2 && !buffering_ && !paused_ && !seeking_){progress_+=delta;if(progress_>=.25)started_=true;}
  // A clock discontinuity is not evidence of insufficient bandwidth. Do not
  // rewrite PTS here: demux/decoder synchronization remains mpv's responsibility.
  if(position_>=0 && std::abs(delta)>2 && !paused_ && !seeking_){
   clockGuardUntil_=seconds+8;stable_=low_=0;ratio_=previousCache_=-1;
  }
  position_=*e.number;
 }else if(e.name=="demuxer-cache-duration"){
  cache_=e.number && std::isfinite(*e.number) && *e.number>=0 && *e.number<=3600?*e.number:-1;cacheAt_=seconds;
 }else if(e.name=="cache-speed" || e.name=="audio-bitrate" || e.name=="video-bitrate"){
  const double value=e.number && std::isfinite(*e.number) && *e.number>=0 && *e.number<=1e10?*e.number:-1;
  if(e.name=="cache-speed"){rate_=value;rateAt_=seconds;}
  else if(e.name=="audio-bitrate"){audio_=value;audioAt_=seconds;}
  else {video_=value;videoAt_=seconds;}
 }else if(e.name=="pause")paused_=e.boolean.value_or(false);
 else if(e.name=="seeking" && e.boolean.value_or(false)){seeking_=true;started_=false;position_=-1;progress_=0;stable_=low_=0;}

 else if(e.name=="paused-for-cache" && e.boolean){
  const bool value=*e.boolean;
  if(value && !buffering_){if(started_ && !seeking_ && !paused_ && seconds>=clockGuardUntil_ &&
    (cache_<0 || seconds-cacheAt_>2 || cache_<2))resume_=std::min(12,std::max(4,resume_*2));stable_=low_=0;}
  buffering_=value;
 }
}
std::string AdaptiveBuffer::update(double seconds){
 if(!enabled_ || closed_ || !std::isfinite(seconds))return {};
 const auto dt=std::clamp(seconds-last_,0.0,1.0);last_=seconds;
 const bool playing=started_ && !buffering_ && !paused_ && !seeking_;
 const bool known=cache_>=0 && seconds-cacheAt_<=2;
 // At most one scalar estimator update per second, irrespective of event/FPS
 // frequency. Missing/stale bitrate is not interpreted as zero consumption.

 if(seconds-sampleAt_>=1){
  const double bitrate=(audio_>0 && seconds-audioAt_<=5?audio_:0)+(video_>0 && seconds-videoAt_<=5?video_:0);
  if(playing && known && seconds>=clockGuardUntil_ && rate_>=0 && seconds-rateAt_<=2 && bitrate>0){
   const double sample=std::clamp(rate_*8/bitrate,0.0,8.0);
   ratio_=ratio_<0?sample:ratio_*.75+sample*.25;
   falling_=previousCache_>=0 && cache_<previousCache_-.15;
  }else {ratio_=-1;falling_=false;}
  previousCache_=known?cache_:-1;sampleAt_=seconds;
 }
 if(playing && seconds>=clockGuardUntil_){
  // Filling cache may throttle reads: low rate alone is never starvation.
  // Sustained low reserve or a falling reserve with inadequate delivery only
  // increases read-ahead, never forces a pause or a longer resume threshold.
  const bool risk=known && (cache_<2 || (cache_<6 && ratio_>=0 && ratio_<1.15 && falling_));
  low_=risk?low_+dt:0;if(low_>=3)boost_=true;
  stable_=known && cache_>=2?stable_+dt:0;
  if(stable_>=45){resume_=std::max(2,resume_-2);boost_=false;stable_=0;}
 }else {low_=stable_=0;}
 std::string commands;
 if(resume_!=sentResume_){sentResume_=resume_;commands+="{\"command\":[\"set_property\",\"cache-pause-wait\","+std::to_string(resume_)+"]}\n";}
 const int ahead=aheadSeconds();if(ahead!=sentAhead_){sentAhead_=ahead;commands+="{\"command\":[\"set_property\",\"cache-secs\","+std::to_string(ahead)+"]}\n";
  const int bytes=std::clamp(ahead*4*1024*1024,64*1024*1024,192*1024*1024);
  if(bytes!=sentBytes_){sentBytes_=bytes;commands+="{\"command\":[\"set_property\",\"demuxer-max-bytes\","+std::to_string(bytes)+"]}\n";}}
 if(!commands.empty())commands.pop_back();return commands;
}
}
