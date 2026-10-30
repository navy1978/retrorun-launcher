#include "RcloneProcess.h"
#include "RcloneApi.h"
#include "BackupLog.h"
#include <array>
#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <iostream>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <sys/resource.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif
namespace backup_restore {
std::string rcloneRun(const std::string& config,const std::vector<std::string>& arguments,
 std::size_t outputLimit,std::uint64_t fileLimit,std::uint64_t progressBase,std::uint64_t progressTotal,std::uint64_t progressFile){
 struct stat info{};
 if(config.empty() || lstat(config.c_str(),&info) || !S_ISREG(info.st_mode) || info.st_size>1024*1024 || (info.st_mode&0077))
  throw cloud::Error("configuration","Add a cloud account before uploading a backup.");
 const auto program=cloud::executable();
 std::vector<std::string> values{program,"--config",config,"--log-level","NOTICE","--use-json-log","--stats","500ms","--stats-log-level","NOTICE",
  "--retries","1","--low-level-retries","2","--contimeout","15s","--timeout","60s",
  "--transfers","1","--checkers","1","--buffer-size","256k","--multi-thread-streams","0"};
 values.insert(values.end(),arguments.begin(),arguments.end());std::vector<char*> argv;
 for(auto& value:values)argv.push_back(value.data());argv.push_back(nullptr);
 backup_log::configure(config);backup_log::write("rclone command",arguments.empty()?"request":arguments.front());
 int pipes[2],errors[2];if(pipe(pipes))throw std::runtime_error("Cannot start cloud transfer");
 if(pipe(errors)){close(pipes[0]);close(pipes[1]);throw std::runtime_error("Cannot start cloud transfer");}
 for(int fd:{pipes[0],pipes[1],errors[0],errors[1]})fcntl(fd,F_SETFD,FD_CLOEXEC);
 const auto parent=getpid();const pid_t child=fork();
 if(child==0){
#ifdef __linux__
  if(prctl(PR_SET_PDEATHSIG,SIGKILL) || getppid()!=parent)_exit(127);
#endif
  if(dup2(pipes[1],STDOUT_FILENO)<0 || dup2(errors[1],STDERR_FILENO)<0)_exit(127);
  const int null=open("/dev/null",O_RDONLY);if(null<0 || dup2(null,STDIN_FILENO)<0)_exit(127);
  for(int fd:{pipes[0],pipes[1],errors[0],errors[1],null})if(fd>2)close(fd);
  if(fileLimit){const rlimit limit{static_cast<rlim_t>(fileLimit),static_cast<rlim_t>(fileLimit)};if(setrlimit(RLIMIT_FSIZE,&limit))_exit(127);}
  execv(program.c_str(),argv.data());_exit(127);
 }
 close(pipes[1]);close(errors[1]);if(child<0){close(pipes[0]);close(errors[0]);throw std::runtime_error("Cannot start cloud transfer");}
 std::string output,errorBuffer,lastError;std::array<char,8192> bytes{};bool bad=false;
 pollfd descriptors[2]{{pipes[0],POLLIN,0},{errors[0],POLLIN,0}};unsigned open=2;std::uint64_t previous=progressBase;
 while(open && !bad){
  const auto ready=poll(descriptors,2,-1);if(ready<0){if(errno==EINTR)continue;bad=true;break;}
  for(unsigned i=0;i<2;++i){auto& fd=descriptors[i];if(fd.fd<0 || !fd.revents)continue;
   const auto n=read(fd.fd,bytes.data(),bytes.size());if(n<0 && errno==EINTR)continue;if(n<0){bad=true;break;}
   if(!n){close(fd.fd);fd.fd=-1;--open;continue;}
   if(i==0){if(std::size_t(n)>outputLimit-output.size()){bad=true;break;}output.append(bytes.data(),std::size_t(n));}
   else{
    errorBuffer.append(bytes.data(),std::size_t(n));std::size_t end;
    while((end=errorBuffer.find('\n'))!=std::string::npos){auto line=errorBuffer.substr(0,end);errorBuffer.erase(0,end+1);
     try{ServiceJson record(line);const auto message=record.get("msg");if(record.get("level")=="error" || record.get("level")=="fatal")lastError=message;
      const auto raw=record.get("stats",false);if(!raw.empty() && raw!="null" && progressTotal){auto stats=record.object("stats");const auto transferred=std::min(progressFile,stats.number("bytes"));const auto done=std::max(previous,progressBase+transferred);previous=done;
       std::cout<<"RETRORUN_PROGRESS "<<done<<' '<<progressTotal<<'\n'<<std::flush;
       auto speed=stats.get("speed",false);char* tail=nullptr;const double rate=std::strtod(speed.c_str(),&tail);if(tail && *tail==0 && rate>=0 && rate<1e12)std::cout<<"RETRORUN_RATE "<<static_cast<std::uint64_t>(rate)<<'\n'<<std::flush;
      }
     }catch(const std::exception&){}
    }
    if(errorBuffer.size()>16384)errorBuffer.clear();
   }
  }
 }
 for(auto& fd:descriptors)if(fd.fd>=0)close(fd.fd);if(bad)kill(child,SIGKILL);int status=0;pid_t waited;
 do{waited=waitpid(child,&status,0);}while(waited<0 && errno==EINTR);
 backup_log::write("rclone exit",waited==child && WIFEXITED(status)?std::to_string(WEXITSTATUS(status)):"interrupted");
 if(bad || waited!=child || !WIFEXITED(status) || WEXITSTATUS(status)){
  backup_log::write("Cloud transfer failed",lastError);cloud::fail(lastError);
 }
 return output;
}
}
