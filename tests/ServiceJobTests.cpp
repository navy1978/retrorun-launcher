#include "launch/ServiceJob.h"
#include <filesystem>
#include <fstream>
#include <thread>
#include <iostream>
#include <stdexcept>
#include <unistd.h>
#include <csignal>
#include <cerrno>
namespace fs=std::filesystem;
void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
void wait(ServiceJob& job){for(int i=0;i<500 && job.running();++i){job.poll();std::this_thread::sleep_for(std::chrono::milliseconds(5));}require(!job.running(),"Helper did not finish");}
int main(){
 auto root=fs::temp_directory_path()/("service-job-test-"+std::to_string(getpid()));fs::create_directory(root);
 struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{root};
 try{
    auto helper=root/"helper.sh";
    std::ofstream(helper)<<"#!/bin/sh\nread -r value\n[ \"$value\" = 'synthetic secret' ] || exit 2\nprintf '<ok/>'\n";
    fs::permissions(helper,fs::perms::owner_all);
    ServiceJob job;require(job.start(helper,{},"synthetic secret"),"Cannot start helper");wait(job);
    require(job.succeeded() && job.response()=="<ok/>","Secret stdin or bounded reply failed");
    require(!job.start(root/"missing",{}),"Unavailable helper accepted");
    std::ofstream(helper)<<"#!/bin/sh\nexec sleep 5\n";
    require(job.start(helper,{},"",1),"Cannot start timeout fixture");wait(job);
    require(!job.succeeded() && job.error()=="Service timed out","Deadline did not stop helper");
    require(job.start(helper,{}),"Cannot start cancel fixture");job.stop();require(!job.running(),"Cancel did not reap child");
    const auto descendant=root/"descendant.pid";
    std::ofstream(helper)<<"#!/bin/sh\nsleep 20 &\necho $! > '"<<descendant.string()<<"'\nwait\n";
    require(job.start(helper,{},"",30,true),"Cannot start grouped cancel fixture");
    for(int i=0;i<100 && !fs::exists(descendant);++i)std::this_thread::sleep_for(std::chrono::milliseconds(5));
    int child=0;std::ifstream(descendant)>>child;require(child>1,"Renderer descendant did not start");job.stop();
    bool stopped=false;
    for(int i=0;i<100;++i){
        if(kill(child,0)<0 && errno==ESRCH){stopped=true;break;}
#ifdef __linux__
        std::ifstream status("/proc/"+std::to_string(child)+"/stat");std::string line;std::getline(status,line);const auto end=line.rfind(')');
        if(end!=std::string::npos && line.substr(end+1,3)==" Z "){stopped=true;break;}
#endif
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    require(stopped,"Cancelled renderer descendant kept running");
    std::ofstream(helper)<<"#!/bin/sh\nprintf 'RETRORUN_PROGRESS 0 20\\n'\nsleep 0.05\nprintf 'RETRORUN_PROGRESS 20 20\\n<ok/>'\n";
    require(job.start(helper,{},"",30,false,true),"Cannot start progress fixture");wait(job);
    require(job.succeeded() && job.transferred()==20 && job.transferTotal()==20 && job.response()=="<ok/>","Progress records corrupted XML reply");
    std::ofstream(helper)<<"#!/bin/sh\nprintf 'RETRORUN_PROGRESS bad 20\\n'\n";
    require(job.start(helper,{},"",30,false,true),"Cannot start malformed progress fixture");wait(job);
    require(!job.succeeded() && job.error()=="Invalid service progress","Malformed progress accepted");
    std::ofstream(helper)<<"#!/bin/sh\nread -r initial\nprintf 'RETRORUN_EVENT <event stage=\"choice\"/>\\n'\nread -r answer\n[ \"$answer\" = '<answer value=\"yes\"/>' ] || exit 2\nprintf 'RETRORUN_RATE 42\\n<ok/>'\n";
    require(job.start(helper,{},"initial",30,true,true,true),"Cannot start interactive helper");
    for(int i=0;i<100 && !job.eventRevision();++i){job.poll();std::this_thread::sleep_for(std::chrono::milliseconds(5));}
    require(job.event()=="<event stage=\"choice\"/>","Service event did not arrive");
    require(job.send("<answer value=\"yes\"/>"),"Cannot answer interactive helper");wait(job);
    require(job.succeeded() && job.response()=="<ok/>" && job.transferRate()==42,"Interactive response/rate corrupted final XML");
    require(!job.send("late"),"Reply accepted after helper exited");
    fs::remove(descendant);
    std::ofstream(helper)<<"#!/bin/sh\nsleep 20 >/dev/null 2>&1 &\necho $! > '"<<descendant.string()<<"'\nprintf '<ok/>'\n";
    require(job.start(helper,{},"",30,true),"Cannot start successful group fixture");wait(job);
    require(job.succeeded(),"Grouped helper failed");std::ifstream(descendant)>>child;stopped=false;
    for(int i=0;i<100;++i){
        if(kill(child,0)<0 && errno==ESRCH){stopped=true;break;}
#ifdef __linux__
        std::ifstream status("/proc/"+std::to_string(child)+"/stat");std::string line;std::getline(status,line);const auto end=line.rfind(')');
        if(end!=std::string::npos && line.substr(end+1,3)==" Z "){stopped=true;break;}
#endif
        std::this_thread::sleep_for(std::chrono::milliseconds(5));
    }
    require(stopped,"Completed job left a background descendant");
    std::cout<<"Async helper secret transport, completion, deadline and cancellation passed\n";
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
