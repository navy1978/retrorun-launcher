#include "RcloneApi.h"
#include "BackupLog.h"
#include <curl/curl.h>
#include <algorithm>
#include <chrono>
#include <thread>
#include <memory>
#include <cstdlib>
#include <cerrno>
#include <fcntl.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif
namespace cloud {
void fail(const std::string& raw){
 auto text=raw;std::transform(text.begin(),text.end(),text.begin(),[](unsigned char c){return std::tolower(c);});
 if(text.find("object not found")!=std::string::npos || text.find("directory not found")!=std::string::npos || text.find("404")!=std::string::npos)throw Error("not-found","This cloud file is no longer available.");
 if(text.find("invalid_grant")!=std::string::npos || text.find("unauthorized")!=std::string::npos || text.find("authentication")!=std::string::npos || text.find("expired")!=std::string::npos || text.find("401")!=std::string::npos)
  throw Error("authentication","Sign in again to reconnect this account.");
 if(text.find("quota")!=std::string::npos || text.find("insufficientstorage")!=std::string::npos)throw Error("quota","There is not enough space in your cloud account.");
 if(text.find("no space left")!=std::string::npos)throw Error("storage","There is not enough space on the console.");
 if(text.find("no such host")!=std::string::npos || text.find("network")!=std::string::npos || text.find("timeout")!=std::string::npos || text.find("connect")!=std::string::npos)
  throw Error("network","Cannot connect. Check Wi-Fi and try again.");
 if(text.find("knownhosts")!=std::string::npos || text.find("host key")!=std::string::npos)throw Error("host-key","The server identity changed. Check the server before reconnecting.");
 throw Error("unavailable","Cloud storage is unavailable. Check the account and try again.");
}
std::string executable(){const char* value=std::getenv("RETRORUN_RCLONE_EXECUTABLE");std::string path=value && *value?value:"/usr/bin/rclone";
 if(path.front()!='/' || access(path.c_str(),X_OK))throw Error("unavailable","Cloud storage is unavailable in this build.");return path;}
void privateConfig(const std::filesystem::path& path){
 if(!path.is_absolute())throw Error("configuration","Cloud settings are unavailable.");
 std::error_code error;std::filesystem::create_directories(path.parent_path(),error);if(error)throw Error("configuration","Cannot save cloud settings.");
 struct stat st{};if(lstat(path.parent_path().c_str(),&st) || !S_ISDIR(st.st_mode) || st.st_uid!=geteuid())throw Error("configuration","Cloud settings folder is unavailable.");
 chmod(path.parent_path().c_str(),0700);
 const int fd=open(path.c_str(),O_RDWR|O_CREAT|O_NOFOLLOW|O_CLOEXEC,0600);
 if(fd<0)throw Error("configuration","Cannot open cloud settings.");
 bool valid=!fstat(fd,&st) && S_ISREG(st.st_mode) && st.st_uid==geteuid() && st.st_size<=1024*1024;
 if(valid)valid=fchmod(fd,0600)==0;close(fd);if(!valid)throw Error("configuration","Cloud settings are unavailable.");
}
namespace {
std::size_t receive(char* data,std::size_t a,std::size_t b,void* raw){auto& text=*static_cast<std::string*>(raw);if(a && b>(2*1024*1024-text.size())/a)return 0;text.append(data,a*b);return a*b;}
}
RcloneApi::RcloneApi(const std::filesystem::path& config){
 privateConfig(config);const auto program=executable();auto pattern=(std::filesystem::temp_directory_path()/"rr-cloud-XXXXXX").string();
 auto* dir=mkdtemp(pattern.data());if(!dir)throw Error("storage","Cannot prepare cloud connection.");temporary_=dir;socket_=temporary_/"rc.sock";
 std::vector<std::string> values{program,"rcd","--config",config.string(),"--rc-addr","unix://"+socket_.string(),"--rc-no-auth","--log-level","ERROR","--contimeout","10s","--timeout","30s","--transfers","1","--checkers","1","--buffer-size","256k","--multi-thread-streams","0"};
 std::vector<char*> argv;for(auto& v:values)argv.push_back(v.data());argv.push_back(nullptr);
 const auto parent=getpid();pid_=fork();if(pid_==0){
#ifdef __linux__
  if(prctl(PR_SET_PDEATHSIG,SIGKILL) || getppid()!=parent)_exit(127);
#endif
  const int null=open("/dev/null",O_RDWR);if(null<0)_exit(127);for(int fd:{0,1,2})if(dup2(null,fd)<0)_exit(127);if(null>2)close(null);
  execv(argv[0],argv.data());_exit(127);
 }
 if(pid_<0){stop();throw Error("unavailable","Cannot start cloud storage.");}
 try{
  for(int i=0;i<100;++i){if(std::filesystem::exists(socket_)){call("rc/noop");backup_log::write("rclone started","private Unix control socket");return;}
   int status=0;if(waitpid(pid_,&status,WNOHANG)==pid_){pid_=-1;throw Error("unavailable","Cannot start cloud storage.");}
   std::this_thread::sleep_for(std::chrono::milliseconds(20));}
  throw Error("unavailable","Cloud storage did not start. Try again.");
 }catch(...){stop();throw;}
}
RcloneApi::~RcloneApi(){stop();}
void RcloneApi::stop(){
 if(pid_>0){kill(pid_,SIGTERM);bool done=false;for(int i=0;i<25;++i){int s=0;auto n=waitpid(pid_,&s,WNOHANG);if(n==pid_ || (n<0 && errno==ECHILD)){done=true;break;}std::this_thread::sleep_for(std::chrono::milliseconds(10));}
  if(!done){kill(pid_,SIGKILL);while(waitpid(pid_,nullptr,0)<0 && errno==EINTR){}}pid_=-1;backup_log::write("rclone stopped");}
 if(!temporary_.empty()){std::error_code error;std::filesystem::remove_all(temporary_,error);temporary_.clear();}
}
ServiceJson RcloneApi::call(const std::string& method,const std::string& payload,bool allowError){
 if(method.find_first_not_of("abcdefghijklmnopqrstuvwxyz0123456789/-")!=std::string::npos || payload.size()>1024*1024)throw Error("configuration","Invalid cloud request.");
 std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> curl(curl_easy_init(),curl_easy_cleanup);if(!curl)throw Error("unavailable","Cloud storage is unavailable.");
 std::string text;curl_slist* headers=curl_slist_append(nullptr,"Content-Type: application/json");
 struct Headers{curl_slist* p;~Headers(){curl_slist_free_all(p);}} cleanup{headers};
 const auto url="http://localhost/"+method;
 if(curl_easy_setopt(curl.get(),CURLOPT_UNIX_SOCKET_PATH,socket_.c_str())!=CURLE_OK)throw Error("unavailable","Private cloud connections are unavailable in this build.");curl_easy_setopt(curl.get(),CURLOPT_URL,url.c_str());curl_easy_setopt(curl.get(),CURLOPT_PROTOCOLS,long(CURLPROTO_HTTP));
 curl_easy_setopt(curl.get(),CURLOPT_PROXY,"");curl_easy_setopt(curl.get(),CURLOPT_POSTFIELDS,payload.data());curl_easy_setopt(curl.get(),CURLOPT_POSTFIELDSIZE,long(payload.size()));curl_easy_setopt(curl.get(),CURLOPT_HTTPHEADER,headers);
 curl_easy_setopt(curl.get(),CURLOPT_NOSIGNAL,1L);curl_easy_setopt(curl.get(),CURLOPT_TIMEOUT,5L);curl_easy_setopt(curl.get(),CURLOPT_WRITEFUNCTION,receive);curl_easy_setopt(curl.get(),CURLOPT_WRITEDATA,&text);
 const auto result=curl_easy_perform(curl.get());long code=0;curl_easy_getinfo(curl.get(),CURLINFO_RESPONSE_CODE,&code);
 if(result!=CURLE_OK)throw Error("unavailable","Cloud storage stopped responding. Try again.");
 ServiceJson reply(std::move(text));
 if(code>=400 || !reply.get("error").empty()){
  const auto error=reply.get("error");backup_log::write("rclone "+method+" failed",std::to_string(code)+" "+error);
  if(!allowError)fail(error);
 }else if(method!="job/status" && method!="core/stats" && method!="config/oauthstatus")backup_log::write("rclone "+method,"status "+std::to_string(code));
 return reply;
}
ServiceJson RcloneApi::waitJob(std::uint64_t id,const std::function<void()>& tick){
 for(int i=0;i<2400;++i){if(tick)tick();auto reply=call("job/status","{\"jobid\":"+std::to_string(id)+"}");
  if(reply.boolean("finished")){if(!reply.boolean("success")){backup_log::write("rclone job failed",reply.get("error"));fail(reply.get("error"));}return reply.object("output");}
  std::this_thread::sleep_for(std::chrono::milliseconds(250));
 }throw Error("network","Cloud request timed out. Try again.");
}
}
