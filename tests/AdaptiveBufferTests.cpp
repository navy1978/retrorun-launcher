#include "AdaptiveBuffer.h"
#include <iostream>
#include <stdexcept>
using namespace media;
void check(bool v,const char* why){if(!v)throw std::runtime_error(why);}
MpvEvent prop(const char* name,bool value){MpvEvent e;e.type="property-change";e.name=name;e.boolean=value;return e;}
MpvEvent duration(double value){MpvEvent e;e.type="property-change";e.name="demuxer-cache-duration";e.number=value;return e;}
void playing(AdaptiveBuffer& p,double at){p.event(prop("paused-for-cache",false),at);MpvEvent e;e.type="playback-restart";p.event(e,at);e.type="property-change";e.name="time-pos";e.number=0;p.event(e,at);e.number=.4;p.event(e,at);}
MpvEvent type(const char* name){MpvEvent e;e.type=name;return e;}
void stall(AdaptiveBuffer& p,double at){p.event(prop("paused-for-cache",false),at);p.event(prop("paused-for-cache",true),at);}
int main(){try{
 AdaptiveBuffer p;p.reset(true);check(p.resumeSeconds()==2 && p.aheadSeconds()==10 && p.update(0).empty(),"fast start policy wrong");
 p.event(type("playback-restart"),0);p.event(prop("paused-for-cache",true),.1);check(p.resumeSeconds()==2,"initial buffering counted as underrun");p.event(prop("paused-for-cache",false),1);playing(p,1);
 stall(p,3);auto commands=p.update(3);check(p.resumeSeconds()==4 && commands.find("cache-pause-wait\",4")!=std::string::npos,"first underrun not adapted");check(commands.back()!='\n' && p.update(3).empty(),"duplicate commands or empty IPC message");
 p.event(prop("paused-for-cache",true),4);check(p.resumeSeconds()==4,"duplicate notification raised reserve");stall(p,5);check(p.resumeSeconds()==8,"repeated underrun not adapted");stall(p,6);stall(p,7);check(p.resumeSeconds()==12 && p.aheadSeconds()<=30,"policy unbounded");
 p.event(prop("paused-for-cache",false),8);p.event(prop("pause",true),8);stall(p,9);check(p.resumeSeconds()==12,"manual pause miscounted");p.event(prop("pause",false),10);p.event(type("seek"),10);stall(p,10);check(p.resumeSeconds()==12,"seek counted as starvation");p.event(prop("paused-for-cache",false),11);playing(p,11);p.update(11);
 p.update(4000);check(p.resumeSeconds()==12,"clock jump drained reserve");for(int i=1;i<=45;++i){p.event(duration(4),4000+i);p.update(4000+i);}check(p.resumeSeconds()==10,"stable playback did not reduce reserve");
 p.reset(true);playing(p,0);for(int i=0;i<=4;++i){p.event(duration(1),i);p.update(i);}check(p.resumeSeconds()==2 && p.aheadSeconds()==20,"low reserve should prefetch without forcing a pause");
 p.reset(true);playing(p,0);p.event(duration(1),0);for(int i=1;i<=6;++i)p.update(i);check(p.aheadSeconds()==10,"stale measurement adapted prefetch");
 p.event(type("seek"),7);stall(p,8);check(p.resumeSeconds()==2,"user seek raised reserve");playing(p,9);stall(p,10);check(p.resumeSeconds()==4,"post-seek real underrun ignored");p.event(type("end-file"),11);check(p.update(12).empty(),"closed stream policy still active");
 p.reset(false);playing(p,0);stall(p,1);check(p.resumeSeconds()==2 && p.update(2).empty(),"local playback adapted");p.reset(true);check(p.resumeSeconds()==2 && p.aheadSeconds()==10,"new stream inherited old policy");
 // Arrival rate is bytes/sec, bitrates are bits/sec. A falling reserve above
 // the emergency threshold must still trigger earlier read-ahead.
 auto scalar=[](const char* name,double v){MpvEvent e;e.type="property-change";e.name=name;e.number=v;return e;};
 p.reset(true);playing(p,0);
 for(int i=0;i<=5;++i){p.event(duration(5.8-i*.3),i);p.event(scalar("cache-speed",50000),i);p.event(scalar("video-bitrate",800000),i);p.event(scalar("audio-bitrate",128000),i);p.update(i);}
 check(p.aheadSeconds()==20 && p.resumeSeconds()==2,"sustained delivery deficit did not prefetch without delaying playback");
 p.reset(true);playing(p,0);
 for(int i=0;i<=8;++i){p.event(duration(5),i);p.event(scalar("cache-speed",0),i);p.event(scalar("video-bitrate",800000),i);p.update(i);}
 check(p.aheadSeconds()==10,"throttled reads with stable cache treated as starvation");
 p.reset(true);playing(p,0);p.event(duration(10),1);stall(p,1);check(p.resumeSeconds()==2,"buffer pause with healthy reserve treated as network underrun");
 p.reset(true);playing(p,0);p.event(scalar("time-pos",7),1);p.event(duration(.2),1);stall(p,1);p.update(1);
 check(p.resumeSeconds()==2,"clock gap inflated resume delay");
 p.event(prop("paused-for-cache",false),2);for(int i=2;i<=7;++i){p.event(duration(.2),i);p.update(i);}
 check(p.aheadSeconds()==10,"clock discontinuity inflated prefetch");
 p.event(duration(.2),10);stall(p,10);check(p.resumeSeconds()==4,"clock guard suppressed later genuine underrun");
 p.reset(true);playing(p,0);stall(p,1);p.update(1);for(int i=2;i<70;++i)p.update(i);check(p.resumeSeconds()==4,"unknown cache falsely counted as stable");
 p.reset(true);playing(p,0);for(int i=0;i<10;++i){p.event(duration(5-i*.2),i);p.event(scalar("cache-speed",0.0/0.0),i);p.event(scalar("video-bitrate",800000),i);p.update(i);}
 check(p.aheadSeconds()==10,"invalid throughput affected prefetch");
 auto e=MpvEvent::parse(R"({"event":"property-change","name":"demuxer-cache-duration","data":1.75})");check(e && e->number && *e->number==1.75,"fractional cache duration lost");e=MpvEvent::parse(R"({"event":"property-change","data":null})");check(e && !e->boolean && !e->number,"missing telemetry invented");e=MpvEvent::parse(R"({"data":1e309})");check(!e || !e->number,"nonfinite telemetry accepted");check(!MpvEvent::parse("{} trailing"),"malformed event accepted");
 std::cout<<"Adaptive start/recovery, stable decay, seek/pause, freshness, bounds and shared IPC parsing passed\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}}
