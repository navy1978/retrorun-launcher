#include "launch/ServiceJob.h"
#include <filesystem>
#include <fstream>
#include <thread>
#include <iostream>
#include <stdexcept>
#include <unistd.h>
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
    std::cout<<"Async helper secret transport, completion, deadline and cancellation passed\n";
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
