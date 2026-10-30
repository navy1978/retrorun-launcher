#include "ServiceJob.h"
#include <cerrno>
#include <charconv>
#include <string_view>
#include <csignal>
#include <fcntl.h>
#include <sys/wait.h>
#include <unistd.h>
#include <pthread.h>

bool ServiceJob::start(const std::filesystem::path& program,std::vector<std::string> arguments,const std::string& secret,unsigned seconds,bool processGroup,bool streamProgress,bool interactive){
    if(running())return false;
    stop();group_=processGroup;progress_=streamProgress;bytes_=total_=rate_=eventRevision_=0;event_.clear();response_.clear();error_.clear();complete_=success_=exited_=eof_=false;status_=0;
    if(secret.size()>4095 || access(program.c_str(),X_OK)){error_="Service unavailable";return false;}
    arguments.insert(arguments.begin(),program.string());std::vector<char*> argv;
    for(auto& argument:arguments)argv.push_back(argument.data());argv.push_back(nullptr);
    int out[2],in[2];
    if(pipe(out)){error_="Cannot create service pipe";return false;}
    if(pipe(in)){close(out[0]);close(out[1]);error_="Cannot create service pipe";return false;}
    auto fail=[&]{for(int fd:{out[0],out[1],in[0],in[1]})close(fd);error_="Cannot configure service pipe";return false;};
    for(int fd:{out[0],out[1],in[0],in[1]})if(fcntl(fd,F_SETFD,FD_CLOEXEC)<0)return fail();
    if(fcntl(out[0],F_SETFL,O_NONBLOCK)<0)return fail();
    // Pre-fill this small pipe while our read end is open: no SIGPIPE race if
    // the helper rejects a request before reading its secret.
    const auto payload=secret+"\n";std::size_t sent=0;
    while(sent<payload.size()){
        const auto count=write(in[1],payload.data()+sent,payload.size()-sent);
        if(count<0 && errno==EINTR)continue;
        if(count<=0)return fail();sent+=static_cast<std::size_t>(count);
    }
    pid_=fork();
    if(pid_==0){
        if(group_ && setpgid(0,0))_exit(127);
        if(dup2(out[1],STDOUT_FILENO)<0 || dup2(in[0],STDIN_FILENO)<0)_exit(127);
        int null=open("/dev/null",O_WRONLY);if(null>=0){dup2(null,STDERR_FILENO);close(null);}
        for(int fd:{out[0],out[1],in[0],in[1]})if(fd>2)close(fd);
        execv(argv[0],argv.data());_exit(127);
    }
    if(pid_>0 && group_)setpgid(pid_,pid_);
    close(out[1]);close(in[0]);
    if(interactive){input_=in[1];fcntl(input_,F_SETFL,O_NONBLOCK);}else close(in[1]);
    if(pid_<0){if(input_>=0){close(input_);input_=-1;}close(out[0]);error_="Cannot start service";return false;}
    output_=out[0];deadline_=std::chrono::steady_clock::now()+std::chrono::seconds(seconds);return true;
}
bool ServiceJob::poll(){
    if(!running())return false;
    if(std::chrono::steady_clock::now()>=deadline_){error_="Service timed out";stop();complete_=true;return true;}
    for(int chunk=0;chunk<8 && !eof_;++chunk){
        char buffer[4096];const auto count=read(output_,buffer,sizeof(buffer));
        if(count>0){response_.append(buffer,static_cast<std::size_t>(count));
            if(progress_){
                constexpr std::string_view prefix="RETRORUN_PROGRESS ";
                while(response_.rfind("RETRORUN_",0)==0){
                    const auto end=response_.find('\n');if(end==std::string::npos)break;
                    if(response_.rfind("RETRORUN_EVENT ",0)==0){
                        if(end>65536){error_="Invalid service event";stop();complete_=true;return true;}
                        event_=response_.substr(15,end-15);++eventRevision_;bytes_=total_=rate_=0;
                    }else if(response_.rfind("RETRORUN_RATE ",0)==0){
                        std::uint64_t value=0;auto parsed=std::from_chars(response_.data()+14,response_.data()+end,value);
                        if(parsed.ec!=std::errc{} || parsed.ptr!=response_.data()+end){error_="Invalid service progress";stop();complete_=true;return true;}rate_=value;
                    }else if(response_.rfind(prefix,0)==0){
                        const auto separator=response_.find(' ',prefix.size());std::uint64_t bytes=0,total=0;
                        if(separator==std::string::npos || separator>=end){error_="Invalid service progress";stop();complete_=true;return true;}
                        const auto a=std::from_chars(response_.data()+prefix.size(),response_.data()+separator,bytes);
                        const auto b=std::from_chars(response_.data()+separator+1,response_.data()+end,total);
                        if(a.ec!=std::errc{} || b.ec!=std::errc{} || a.ptr!=response_.data()+separator || b.ptr!=response_.data()+end || bytes<bytes_ || (total && bytes>total)){error_="Invalid service progress";stop();complete_=true;return true;}
                        bytes_=bytes;total_=total;
                    }else{error_="Unknown service event";stop();complete_=true;return true;}
                    response_.erase(0,end+1);
                }
            }
            if(response_.size()>1024*1024){error_="Service response limit exceeded";stop();complete_=true;return true;}}
        else if(count==0)eof_=true;
        else if(errno==EINTR)continue;
        else if(errno==EAGAIN || errno==EWOULDBLOCK)break;
        else{error_="Cannot read service response";stop();complete_=true;return true;}
    }
    if(!exited_){const auto result=waitpid(pid_,&status_,WNOHANG);if(result==pid_)exited_=true;else if(result<0 && errno!=EINTR){error_="Cannot wait for service";stop();complete_=true;return true;}}
    if(!exited_ || !eof_)return false;
    if(group_)kill(-pid_,SIGKILL); // On-demand jobs must not leave background descendants.
    close(output_);output_=-1;if(input_>=0){close(input_);input_=-1;}pid_=-1;complete_=true;success_=WIFEXITED(status_) && WEXITSTATUS(status_)==0;
    if(!success_ && error_.empty())error_="Service request failed";
    return true;
}
void ServiceJob::stop(){
    if(pid_>0){if(group_)kill(-pid_,SIGKILL);else if(!exited_)kill(pid_,SIGKILL);if(!exited_)while(waitpid(pid_,nullptr,0)<0 && errno==EINTR){}}
    pid_=-1;if(input_>=0){close(input_);input_=-1;}if(output_>=0)close(output_);output_=-1;success_=false;
}

bool ServiceJob::send(const std::string& message){
    if(input_<0 || !running() || message.size()>4095 || message.find('\n')!=std::string::npos)return false;
    const auto payload=message+"\n";
    sigset_t blocked,previous,pending;sigemptyset(&blocked);sigaddset(&blocked,SIGPIPE);
    if(pthread_sigmask(SIG_BLOCK,&blocked,&previous))return false;sigpending(&pending);
    ssize_t count;do{count=write(input_,payload.data(),payload.size());}while(count<0 && errno==EINTR);
    if(count<0 && errno==EPIPE && !sigismember(&pending,SIGPIPE)){int signal=0;sigwait(&blocked,&signal);}
    pthread_sigmask(SIG_SETMASK,&previous,nullptr);
    return count==static_cast<ssize_t>(payload.size());
}
