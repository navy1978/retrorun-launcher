#include "MediaPlayer.h"
#include <vector>
#include <algorithm>
#include <cctype>
#include <cerrno>
#include <fcntl.h>
#include <signal.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/wait.h>
#include <unistd.h>
#include <cstring>
#include <thread>
namespace media {
namespace {
// Soglia TS: con 1 s la correzione riscriveva la timeline anche su flussi sani.
double tsRecoveryThreshold(){const char* value=std::getenv("RETRORUN_MPV_TS_THRESHOLD");
 if(!value || !*value)return 5;char* end=nullptr;const double parsed=std::strtod(value,&end);
 return end && !*end && parsed>0 && parsed<=60?parsed:5;}
bool tsRecoveryEnabled(){const char* value=std::getenv("RETRORUN_MPV_TS_RECOVERY");return value && !std::strcmp(value,"1");}
bool mediaDeviceIs(const char* name){
 const char* device=std::getenv("DEVICE_NAME");
 return device && std::strcmp(device,name)==0;
}
bool validSource(const std::string& source){return !source.empty() && source.size()<=8192 &&
 !std::any_of(source.begin(),source.end(),[](unsigned char c){return c<32 || c==127;}) &&
 (source[0]=='/' || source.rfind("https://",0)==0 || source.rfind("http://",0)==0);}
}
bool MpvExternalPlayer::load(const std::string& source){
 if(!running() || quitting_ || !validSource(source))return false;
 // Coalesce rapid navigation, without discarding a partially sent JSON command.
 pendingLoad_=source;overlay_.start(elapsed(),true);nextOverlay_=0;return true;
}

void MpvExternalPlayer::cleanup(){if(fd_>=0)close(fd_);fd_=-1;if(!socket_.empty())unlink(socket_.c_str());if(!directory_.empty())rmdir(directory_.c_str());socket_.clear();directory_.clear();pending_.clear();events_.clear();pendingLoad_.clear();}
bool MpvExternalPlayer::play(const std::string& source){return start(source,false);}
bool MpvExternalPlayer::playWithSoftwareDecoder(const std::string& source){return start(source,true);}
bool MpvExternalPlayer::usesRg552HardwareDecoder(const std::string& source){
#ifdef __linux__
 const char* compatibility=std::getenv("RETRORUN_MPV_SOFTWARE");
 return mediaDeviceIs("RG552") && (!compatibility || std::strcmp(compatibility,"1")!=0) &&
     (source.rfind("http://",0)==0 || source.rfind("https://",0)==0);
#else
 (void)source;
 return false;
#endif
}
bool MpvExternalPlayer::start(const std::string& source,bool softwareDecoder){
 stop();failed_=false;quitting_=false;aspectMode_=0;
 if(!validSource(source) || access(executable_.c_str(),X_OK)){failed_=true;return false;}
 char temp[]="/tmp/retrorun-mpv-XXXXXX";char* dir=mkdtemp(temp);if(!dir){failed_=true;return false;}directory_=dir;socket_=directory_+"/ipc";
 // The OS build disables Lua/JS at compile time. Its option table therefore
 // omits load-scripts/ytdl/osc; passing those flags would abort mpv 0.35.
 std::vector<std::string> args{executable_,"--no-config","--input-default-bindings=no","--input-terminal=no","--input-vo-keyboard=no","--input-cursor=no","--terminal=no","--osd-level=0","--fullscreen","--keep-open=no","--idle=no","--network-timeout=15","--input-ipc-server="+socket_};
 // Network streams need a real reserve before playback/restart. mpv's default
 // one-second resume threshold repeatedly drains on bursty Wi-Fi/HLS delivery.
 // Start with two seconds; IPC feedback grows recovery only for unstable input.
 // These limits cover compressed packet queues, not total process/decoder RAM.
 const bool network=network_=source.rfind("https://",0)==0 || source.rfind("http://",0)==0;
 if(network && tsRecoveryEnabled())args.push_back("--demuxer-lavf-ts-discontinuity-threshold="+std::to_string(tsRecoveryThreshold()));
 if(network)args.insert(args.end(),{"--cache=yes","--cache-secs=10","--cache-pause=yes","--cache-pause-initial=yes","--cache-pause-wait=2","--demuxer-max-bytes=100663296","--demuxer-max-back-bytes=4194304"});
 else args.insert(args.end(),{"--demuxer-max-bytes=16777216","--demuxer-max-back-bytes=4194304"});
#ifdef __linux__
 // GPU consumes Rockchip DRM PRIME frames without copying through the CPU.
 // Mali needs completed GL submissions before aspect/OSD resource changes.
 // The video remains on the zero-copy DRM overlay.
 // Explicit compatibility fallback is retained for images without EGL/MPP.
 const char* legacy=std::getenv("RETRORUN_MPV_SOFTWARE");
 const bool portraitPanel=mediaDeviceIs("RG552");
 const bool softwareIpTv=network && mediaDeviceIs("RG353");
 const bool compatibilityMode=legacy && std::strcmp(legacy,"1")==0;
 if(softwareDecoder || portraitPanel || softwareIpTv){
  // RG552 uses CPU-accessible frames for its portrait-panel transpose.
  // Copy-back keeps that output path while allowing MPP to decode the stream.
  const bool hardwareDecoder=!softwareDecoder && usesRg552HardwareDecoder(source);
  args.insert(args.end(),{"--vo=drm",hardwareDecoder?"--hwdec=rkmpp-copy":"--hwdec=no","--profile=sw-fast"});
  args.push_back(softwareDecoder && !network?"--vd-lavc-threads=2":"--vd-lavc-threads=4");
  if(portraitPanel)args.push_back("--vf=lavfi=[transpose=2]");
 }
 else if(compatibilityMode)args.push_back("--vo=drm");
 else {args.push_back("--vo=gpu");args.push_back("--gpu-context=drm");args.push_back("--opengl-glfinish=yes");args.push_back("--hwdec=rkmpp");args.push_back("--force-window=immediate");}
 args.push_back("--ao=alsa");
#endif
 args.push_back("--");args.push_back(source);
 std::vector<char*> argv;for(auto& a:args)argv.push_back(a.data());argv.push_back(nullptr);
 pid_=fork();if(pid_==0){setpgid(0,0);const int null=open("/dev/null",O_RDWR);if(null>=0){dup2(null,0);dup2(null,1);dup2(null,2);if(null>2)close(null);}execv(argv[0],argv.data());_exit(127);}
 if(pid_<0){failed_=true;cleanup();return false;}setpgid(pid_,pid_);started_=std::chrono::steady_clock::now();overlay_.start(0);buffering_.reset(network);nextOverlay_=0;return true;
}
void MpvExternalPlayer::command(const std::string& json){if(!running() || quitting_)return;if(pending_.size()+json.size()<32768)pending_+=json+"\n";}
double MpvExternalPlayer::elapsed()const{return std::chrono::duration<double>(std::chrono::steady_clock::now()-started_).count();}
void MpvExternalPlayer::showInformation(){overlay_.show(elapsed());}
void MpvExternalPlayer::showControls(){overlay_.showControls(elapsed());}
void MpvExternalPlayer::togglePause(){command("{\"command\":[\"cycle\",\"pause\"]}");}
void MpvExternalPlayer::seekRelative(int seconds){overlay_.show(elapsed());seconds=std::clamp(seconds,-300,300);command("{\"command\":[\"seek\","+std::to_string(seconds)+",\"relative\"]}");}
void MpvExternalPlayer::volume(int direction){command(std::string("{\"command\":[\"add\",\"volume\",")+(direction>0?"5":"-5")+"]}");}
void MpvExternalPlayer::cycleAspect(){
 if(!running())return;aspectMode_=(aspectMode_+1)%3;
 const char* ratios[]={"-1","1.7777777777777777","1.3333333333333333"};
 command(std::string("{\"command\":[\"set_property\",\"video-aspect-override\",")+ratios[aspectMode_]+"]}");
}
bool MpvExternalPlayer::update(){
 if(pid_<0)return false;const auto now=std::chrono::steady_clock::now();int status=0;auto child=waitpid(pid_,&status,WNOHANG);
 if(child==pid_ || (child<0 && errno==ECHILD)){failed_=!quitting_ && (child<0 || !WIFEXITED(status) || WEXITSTATUS(status)!=0 || failed_);pid_=-1;cleanup();return true;}
 if(quitting_ && now-quitAt_>std::chrono::seconds(2)){kill(-pid_,SIGKILL);return false;}
 if(fd_<0){
  const int fd=socket(AF_UNIX,SOCK_STREAM,0);if(fd>=0){fcntl(fd,F_SETFD,FD_CLOEXEC);sockaddr_un address{};address.sun_family=AF_UNIX;std::strncpy(address.sun_path,socket_.c_str(),sizeof(address.sun_path)-1);if(connect(fd,reinterpret_cast<sockaddr*>(&address),sizeof(address))==0){fd_=fd;fcntl(fd_,F_SETFL,O_NONBLOCK);
 const char* properties[]={"cache-buffering-state","paused-for-cache","pause","width","height","hwdec-current","demuxer-cache-duration","cache-speed","audio-bitrate","video-bitrate","time-pos","seeking","video-format","container-fps","volume","mute","video-aspect-override","duration","seekable","estimated-vf-fps","frame-drop-count","decoder-frame-drop-count","avsync"};
 for(std::size_t i=0;i<sizeof(properties)/sizeof(properties[0]);++i)command("{\"command\":[\"observe_property\","+std::to_string(i+1)+","+MediaOverlay::jsonString(properties[i])+"]}");}else close(fd);}
  if(fd_<0 && now-started_>std::chrono::seconds(8)){failed_=true;kill(-pid_,SIGTERM);}return false;
 }
 if(pending_.empty() && !pendingLoad_.empty()){
  network_=pendingLoad_.rfind("http://",0)==0 || pendingLoad_.rfind("https://",0)==0;
  buffering_.reset(network_);failed_=false;
  auto property=[&](const char* name,const std::string& value){command("{\"command\":[\"set_property\","+MediaOverlay::jsonString(name)+","+value+"]}");};
  if(tsRecoveryEnabled())property("demuxer-lavf-ts-discontinuity-threshold",network_?std::to_string(tsRecoveryThreshold()):"0");
  property("cache",network_?"\"yes\"":"\"auto\"");property("cache-secs","10");
  property("cache-pause","true");property("cache-pause-initial","false");
  property("cache-pause-wait",network_?"2":"1");
  property("demuxer-max-bytes",network_?"100663296":"16777216");
  property("demuxer-max-back-bytes",network_?"4194304":"4194304");
  command("{\"command\":[\"loadfile\","+MediaOverlay::jsonString(pendingLoad_)+",\"replace\"]}");
  command("{\"command\":[\"set_property\",\"pause\",false]}");pendingLoad_.clear();
 }
 if(!pending_.empty()){
#ifdef MSG_NOSIGNAL
 const auto n=send(fd_,pending_.data(),pending_.size(),MSG_NOSIGNAL);
#else
 const auto n=send(fd_,pending_.data(),pending_.size(),0);
#endif
 if(n>0)pending_.erase(0,n);else if(n<0 && errno!=EAGAIN && errno!=EINTR){failed_=!quitting_;kill(-pid_,SIGTERM);}
 }
 char buffer[2048];for(int i=0;i<8;++i){auto n=recv(fd_,buffer,sizeof(buffer),MSG_DONTWAIT);if(n<=0)break;events_.append(buffer,n);std::size_t end;while((end=events_.find('\n'))!=std::string::npos){auto event=events_.substr(0,end);events_.erase(0,end+1);if(auto parsed=MpvEvent::parse(event)){const auto seconds=elapsed();
 // Replacement ends the previous file; this is not the end of playback.
 if(parsed->type=="end-file" && parsed->reason=="stop")continue;
 if(parsed->type=="start-file"){overlay_.start(seconds,true);buffering_.reset(network_);nextOverlay_=0;}
 overlay_.event(*parsed,seconds);buffering_.event(*parsed,seconds);}if(overlay_.failed())failed_=true;}if(events_.size()>16384)events_.clear();}
 const auto seconds=elapsed();const auto policy=buffering_.update(seconds);if(!policy.empty())command(policy);if(seconds>=nextOverlay_){nextOverlay_=seconds+.1;const auto osd=overlay_.render(seconds,mediaDeviceIs("RG552"));if(!osd.empty())command(osd);}return false;
}
void MpvExternalPlayer::stop(){if(pid_>0){if(fd_>=0){const char quit[]="{\"command\":[\"quit\"]}\n";
#ifdef MSG_NOSIGNAL
 send(fd_,quit,sizeof(quit)-1,MSG_NOSIGNAL);
#else
 send(fd_,quit,sizeof(quit)-1,0);
#endif
 }
 auto reap=[&](int ticks){for(int i=0;i<ticks;++i){int status;const auto done=waitpid(pid_,&status,WNOHANG);if(done==pid_ || (done<0 && errno==ECHILD)){pid_=-1;return;}std::this_thread::sleep_for(std::chrono::milliseconds(10));}};
 // Give JSON quit a chance to restore DRM/audio before escalating. Sending
 // SIGTERM immediately after quit races normal player teardown on live input.
 if(fd_>=0)reap(50);
 if(pid_>0){kill(-pid_,SIGTERM);reap(20);}
 if(pid_>0){kill(-pid_,SIGKILL);int status;while(waitpid(pid_,&status,0)<0 && errno==EINTR){}pid_=-1;}
 }cleanup();}
}
