#pragma once
#include <string>
#include "MediaOverlay.h"
#include "AdaptiveBuffer.h"
#include <chrono>
#include <sys/types.h>
namespace media {
class MediaPlayer {
public:
 virtual ~MediaPlayer()=default;
 virtual bool play(const std::string& source)=0;
 virtual bool load(const std::string& source)=0;
 virtual void stop()=0;
 virtual void togglePause()=0;
 virtual void seekRelative(int seconds)=0;
 virtual void volume(int direction)=0;
 virtual void cycleAspect()=0;
 virtual bool update()=0;
 virtual bool running()const=0;
 virtual bool failed()const=0;
};
// External, argv-only mpv backend. No SDL, shell, renderer or playlist policy.
class MpvExternalPlayer final:public MediaPlayer {
public:
 explicit MpvExternalPlayer(std::string executable="/usr/bin/mpv"):executable_(std::move(executable)){}
 ~MpvExternalPlayer()override{stop();}
 void presentation(std::string title,OverlayPalette palette={},OverlayLabels labels={}){overlay_.configure(std::move(title),palette,std::move(labels));}
 void programme(std::string title,std::string time,std::string description={},std::string next={}){overlay_.programme(std::move(title),std::move(time),std::move(description),std::move(next));}
 void battery(int percent,bool charging){overlay_.battery(percent,charging);}
 void showInformation();
 void showControls();
 void showStatistics(){overlay_.showStatistics(elapsed());}
 void showProgramme(){overlay_.showProgramme(elapsed());}
 bool scrollProgramme(int direction){return overlay_.scrollProgramme(direction);}
 bool dismissPanel(){return overlay_.dismissPanel(elapsed());}
 void brightness(int percent){overlay_.brightness(percent,elapsed());}
 bool play(const std::string& source)override;
 // Explicit portable file-video path; leaves normal IPTV playback unchanged.
 bool playWithSoftwareDecoder(const std::string& source);
 bool load(const std::string& source)override;
 void stop()override;
 void togglePause()override;
 void seekRelative(int seconds)override;
 void volume(int direction)override;
 void cycleAspect()override;
 bool update()override;
 bool running()const override{return pid_>0;}
 bool failed()const override{return failed_;}
 static bool usesRg552HardwareDecoder(const std::string& source);
 bool playbackStarted()const{return overlay_.status().started;}
private:
 bool start(const std::string& source,bool softwareDecoder);
 void command(const std::string& json);
 void cleanup();
 double elapsed()const;
 MediaOverlay overlay_;
 AdaptiveBuffer buffering_;
 double nextOverlay_=0;
 int aspectMode_=0;
 std::string executable_,directory_,socket_,pending_,events_,pendingLoad_;
 pid_t pid_=-1;int fd_=-1;bool failed_=false,quitting_=false,network_=false;
 std::chrono::steady_clock::time_point started_,quitAt_;
};
}
