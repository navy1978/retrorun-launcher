#include "launch/ScrapeJob.h"
#include <chrono>
#include <cstdlib>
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
        else if(std::string(argv[4])=="generated")std::cout<<"RESULT 0 1 0 0\nARTWORK 0 1\nUPDATED 1"<<std::endl;
        else if(std::string(argv[4])=="artwork")std::cout<<"RESULT 106 0 0 1\nARTWORK 83 24"<<std::endl;
        else if(std::string(argv[4])!="cancel")std::cout<<"RESULT 1 0 0 2"<<std::endl;
        else sleep(10);
        return 0;
    }
    try {
        const char* old=std::getenv("RETRORUN_SCRAPER");const bool had=old!=nullptr;const std::string previous=old?old:"";
        struct Restore{bool had;std::string previous;~Restore(){if(had)setenv("RETRORUN_SCRAPER",previous.c_str(),1);else unsetenv("RETRORUN_SCRAPER");}} restore{had,previous};
        unsetenv("RETRORUN_SCRAPER");
        require(ScrapeJob::resolveExecutable("/prefix/bin")=="/prefix/bin/retrorun-scraper","Default installed backend path changed");
        setenv("RETRORUN_SCRAPER","/backend with spaces/retrorun-scraper",1);
        require(ScrapeJob::resolveExecutable("/prefix/bin")=="/backend with spaces/retrorun-scraper","Backend override ignored");
        ScrapeJob job;
        require(!job.start(ScrapeJob::resolveExecutable("/prefix/bin"),"config","finish") && !job.running(),"Missing autonomous backend must fail without fallback or a child");
        unsetenv("RETRORUN_SCRAPER");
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
        require(job.start(std::filesystem::absolute(argv[0]),"config","generated"),"Generated provenance job failed");
        for(int i=0;i<200 && job.running();++i){job.poll();usleep(10000);}
        require(job.succeeded() && job.changedMetadata(),"Unmatched generated provenance did not invalidate metadata/negative caches");
        require(job.start(std::filesystem::absolute(argv[0]),"config","artwork"),"Artwork result job failed");
        for(int i=0;i<200 && job.running();++i){job.poll();usleep(10000);}
        require(job.succeeded() && job.message()=="Matched 106 | Unmatched 0 | Failed 0 | Skipped 1\nCovers 83 | Without artwork 24",
                "Recognized ROMs must not imply complete artwork");
        require(job.start(std::filesystem::absolute(argv[0]),"config with spaces.cfg","cancel"),"Cancellation job failed to start");
        const auto start=std::chrono::steady_clock::now();
        job.stop();
        require(!job.running() && std::chrono::steady_clock::now()-start<std::chrono::seconds(1),"Cancellation blocks UI shutdown");
        std::cout<<"Async scraper result and cancellation passed\n";
    }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
