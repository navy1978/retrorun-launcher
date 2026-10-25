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
void MpvExternalPlayer::cleanup(){if(fd_>=0)close(fd_);fd_=-1;if(!socket_.empty())unlink(socket_.c_str());if(!directory_.empty())rmdir(directory_.c_str());socket_.clear();directory_.clear();pending_.clear();events_.clear();}
bool MpvExternalPlayer::play(const std::string& source){
 stop();failed_=false;quitting_=false;
 if(source.empty() || source.size()>8192 || std::any_of(source.begin(),source.end(),[](unsigned char c){return c<32 || c==127;}) ||
  !(source[0]=='/' || source.rfind("https://",0)==0 || source.rfind("http://",0)==0) || access(executable_.c_str(),X_OK)){failed_=true;return false;}
 char temp[]="/tmp/retrorun-mpv-XXXXXX";char* dir=mkdtemp(temp);if(!dir){failed_=true;return false;}directory_=dir;socket_=directory_+"/ipc";
 // The OS build disables Lua/JS at compile time. Its option table therefore
 // omits load-scripts/ytdl/osc; passing those flags would abort mpv 0.35.
 std::vector<std::string> args{executable_,"--no-config","--input-default-bindings=no","--input-terminal=no","--input-vo-keyboard=no","--input-cursor=no","--terminal=no","--osd-level=0","--fullscreen","--keep-open=no","--idle=no","--network-timeout=15","--demuxer-max-bytes=16777216","--demuxer-max-back-bytes=4194304","--input-ipc-server="+socket_};
#ifdef __linux__
 args.push_back("--vo=drm");args.push_back("--ao=alsa");
#endif
 args.push_back("--");args.push_back(source);
 std::vector<char*> argv;for(auto& a:args)argv.push_back(a.data());argv.push_back(nullptr);
 pid_=fork();if(pid_==0){setpgid(0,0);const int null=open("/dev/null",O_RDWR);if(null>=0){dup2(null,0);dup2(null,1);dup2(null,2);if(null>2)close(null);}execv(argv[0],argv.data());_exit(127);}
 if(pid_<0){failed_=true;cleanup();return false;}setpgid(pid_,pid_);started_=std::chrono::steady_clock::now();return true;
}
void MpvExternalPlayer::command(const std::string& json){if(!running() || quitting_)return;if(pending_.size()+json.size()<4096)pending_+=json+"\n";}
void MpvExternalPlayer::togglePause(){command("{\"command\":[\"cycle\",\"pause\"]}");}
void MpvExternalPlayer::seekRelative(int seconds){seconds=std::clamp(seconds,-300,300);command("{\"command\":[\"seek\","+std::to_string(seconds)+",\"relative\"]}");}
void MpvExternalPlayer::volume(int direction){command(std::string("{\"command\":[\"add\",\"volume\",")+(direction>0?"5":"-5")+"]}");}
bool MpvExternalPlayer::update(){
 if(pid_<0)return false;const auto now=std::chrono::steady_clock::now();int status=0;auto child=waitpid(pid_,&status,WNOHANG);
 if(child==pid_ || (child<0 && errno==ECHILD)){failed_=!quitting_ && (child<0 || !WIFEXITED(status) || WEXITSTATUS(status)!=0 || failed_);pid_=-1;cleanup();return true;}
 if(quitting_ && now-quitAt_>std::chrono::seconds(2)){kill(-pid_,SIGKILL);return false;}
 if(fd_<0){
  const int fd=socket(AF_UNIX,SOCK_STREAM,0);if(fd>=0){fcntl(fd,F_SETFD,FD_CLOEXEC);sockaddr_un address{};address.sun_family=AF_UNIX;std::strncpy(address.sun_path,socket_.c_str(),sizeof(address.sun_path)-1);if(connect(fd,reinterpret_cast<sockaddr*>(&address),sizeof(address))==0){fd_=fd;fcntl(fd_,F_SETFL,O_NONBLOCK);}else close(fd);}
  if(fd_<0 && now-started_>std::chrono::seconds(8)){failed_=true;kill(-pid_,SIGTERM);}return false;
 }
 if(!pending_.empty()){
#ifdef MSG_NOSIGNAL
 const auto n=send(fd_,pending_.data(),pending_.size(),MSG_NOSIGNAL);
#else
 const auto n=send(fd_,pending_.data(),pending_.size(),0);
#endif
 if(n>0)pending_.erase(0,n);else if(n<0 && errno!=EAGAIN && errno!=EINTR){failed_=!quitting_;kill(-pid_,SIGTERM);}
 }
 char buffer[2048];for(int i=0;i<8;++i){auto n=recv(fd_,buffer,sizeof(buffer),MSG_DONTWAIT);if(n<=0)break;events_.append(buffer,n);std::size_t end;while((end=events_.find('\n'))!=std::string::npos){auto event=events_.substr(0,end);events_.erase(0,end+1);event.erase(std::remove_if(event.begin(),event.end(),[](unsigned char c){return std::isspace(c);}),event.end());if(event.find("\"event\":\"end-file\"")!=std::string::npos && event.find("\"reason\":\"error\"")!=std::string::npos)failed_=true;}if(events_.size()>16384)events_.clear();}return false;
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
