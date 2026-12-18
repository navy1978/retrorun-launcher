#pragma once
#include <cstdint>
#include <string>
#include "MpvEvent.h"
namespace media {
struct OverlayPalette {std::uint32_t text=0xEBEBF0,secondary=0x919196,status=0xFFCD40,warning=0xC30019,panel=0x0C0C10,track=0x414146;};
struct OverlayLabels {
 std::string connecting="Connecting...",buffering="Buffering...",paused="Paused",battery="Battery",hardware="HW",software="SW";
 std::string controls="PLAYBACK CONTROLS",playPause="Play / Pause",back="Return to list",leftRight="LEFT / RIGHT",upDown="UP / DOWN";
 std::string seek10="Seek -10 / +10 s",seek30="Seek -30 / +30 s",seek300="Seek -5 / +5 min",volume="Next / Previous channel",information="Channel information",toggleControls="Show / hide controls";
 std::string aspect="Aspect",automatic="Auto",changeAspect="Aspect ratio";
 std::string hint="START: Info   SELECT: Controls",muted="Muted",charging="Charging",unavailable="Unavailable";
 std::string statistics="VIDEO STATISTICS",sourceFps="Source FPS",outputFps="Video FPS (estimate)",dropped="Dropped frames",decoderDropped="Decoder dropped",sync="A/V sync",cache="Buffer",speed="Read speed",brightness="Brightness";
 std::string close="Close",noEpg="No EPG available",next="Next programme",scroll="UP / DOWN: Scroll   B: Close",statsControl="Video statistics",epgControl="Programme details",brightnessKeys="R3 + VOL +/-";
};
struct PlaybackStatus {
 bool started=false,buffering=false,paused=false;
 int bufferPercent=-1,width=0,height=0;
 std::string decoder,codec;
 double aspect=-1;bool aspectKnown=false;
 double position=-1,duration=-1;bool seekable=false;
 double fps=0;int volume=-1;bool muted=false;
 double outputFps=-1,dropped=-1,decoderDropped=-1,sync=0,cache=-1,speed=-1;bool syncKnown=false;
};
// Presentation only: consumes mpv IPC events and a cached battery sample.
// Does not query the OS, touch SDL, access files, or own a timer/thread.
class MediaOverlay {
public:
 void configure(std::string title,OverlayPalette palette={},OverlayLabels labels={});
 void start(double seconds,bool preserveVolume=false);
 void show(double seconds);
 void showControls(double seconds);
 void showStatistics(double seconds);
 void showProgramme(double seconds);
 bool scrollProgramme(int direction);
 bool dismissPanel(double seconds);
 void brightness(int percent,double seconds);
 void battery(int percent,bool charging);
 void programme(std::string title,std::string time,std::string description={},std::string next={});
 void event(const std::string& json,double seconds);
 void event(const MpvEvent& event,double seconds);
 std::string render(double seconds,bool portraitPanel=false);
 const PlaybackStatus& status()const{return status_;}
 bool failed()const{return failed_;}
 bool closing()const{return closing_;}
 static std::string jsonString(const std::string& text);
private:
 void reveal(double seconds);
 std::string title_,last_,programme_,programmeTime_;
 std::string description_,nextProgramme_;int programmePage_=0,brightness_=-1;double brightnessUntil_=0;
 bool statistics_=false,programmeDetails_=false;
 OverlayPalette palette_;
 OverlayLabels labels_;
 PlaybackStatus status_;
 int battery_=-1;bool charging_=false,failed_=false,closing_=false,visible_=false,controls_=false;
 double until_=0,opened_=0;
};
}
