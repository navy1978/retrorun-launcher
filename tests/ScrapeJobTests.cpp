#include "launch/ScrapeJob.h"
#include <chrono>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <unistd.h>

static void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(int argc,char** argv) {
    if(argc==7 && std::string(argv[1])=="--systems") {
        if (std::string(argv[5])!="--mode" || std::string(argv[6])!=(std::string(argv[4])=="overwrite"?"all":"missing")) return 3;
        std::cout<<"PROGRESS 0 1"<<std::endl;
        if(std::string(argv[4])=="skip")std::cout<<"RESULT 0 0 0 2"<<std::endl;
        else if(std::string(argv[4])!="cancel")std::cout<<"RESULT 1 0 0 2"<<std::endl;
        else sleep(10);
        return 0;
    }
    try {
        ScrapeJob job;
        require(job.start(std::filesystem::absolute(argv[0]),"config with spaces.cfg","finish"),"Job failed to start");
        for(int i=0;i<200 && job.running();++i){job.poll();usleep(10000);}
        require(!job.running() && job.message()=="Matched 1 | Unmatched 0 | Failed 0 | Skipped 2","Job lost its final result");
        require(job.start(std::filesystem::absolute(argv[0]),"config with spaces.cfg","overwrite",true),"Overwrite job failed to start");
        for(int i=0;i<200 && job.running();++i){job.poll();usleep(10000);}
        require(!job.running() && job.message()=="Matched 1 | Unmatched 0 | Failed 0 | Skipped 2","Overwrite mode not forwarded");
        require(job.changedMetadata(),"Matched result should refresh metadata");
        require(job.start(std::filesystem::absolute(argv[0]),"config with spaces.cfg","skip"),"Skipped job failed to start");
        for(int i=0;i<200 && job.running();++i){job.poll();usleep(10000);}
        require(!job.running() && !job.changedMetadata() && job.message()=="Matched 0 | Unmatched 0 | Failed 0 | Skipped 2","Skipped scrape should not trigger a library refresh");
        require(job.start(std::filesystem::absolute(argv[0]),"config with spaces.cfg","cancel"),"Cancellation job failed to start");
        const auto start=std::chrono::steady_clock::now();
        job.stop();
        require(!job.running() && std::chrono::steady_clock::now()-start<std::chrono::seconds(1),"Cancellation blocks UI shutdown");
        std::cout<<"Async scraper result and cancellation passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
