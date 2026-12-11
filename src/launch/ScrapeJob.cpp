#include "ScrapeJob.h"
#include <algorithm>
#include <cerrno>
#include <cstdlib>
#include <csignal>
#include <fcntl.h>
#include <sstream>
#include <sys/wait.h>
#include <unistd.h>
#include <vector>

std::filesystem::path ScrapeJob::resolveExecutable(const std::filesystem::path& launcherDirectory)
{
    if (const char* path=std::getenv("RETRORUN_SCRAPER");path && *path) return path;
    return launcherDirectory/"retrorun-scraper";
}

bool ScrapeJob::start(const std::filesystem::path& executable, const std::filesystem::path& config,
                      const std::string& system, bool overwrite,const std::string& rom,bool clearMetadata,const std::vector<std::string>& coverArguments)
{
    if (running()) { message_ = "A scrape is already running"; return false; }
    if (access(executable.c_str(),X_OK)) { message_ = "Scraper executable unavailable"; return false; }
    std::vector<std::string> arguments{executable.string(),"--systems",config.string(),"--system",system,"--mode",overwrite?"all":"missing"};
    arguments.insert(arguments.end(),coverArguments.begin(),coverArguments.end());
    if (!rom.empty()) arguments.insert(arguments.end(),{"--rom",rom});
    if (clearMetadata) arguments.insert(arguments.end(),{"--operation","clear"});
    clearing_=clearMetadata;
    screenScraper_=!clearing_ && std::find(coverArguments.begin(),coverArguments.end(),
        "--screenscraper-account")!=coverArguments.end();
    std::vector<char*> argv;
    for (auto& argument:arguments) argv.push_back(argument.data());
    argv.push_back(nullptr);
    int pipefd[2];
    if (pipe(pipefd)) { message_ = "Cannot create scraper output pipe"; return false; }
    if (fcntl(pipefd[0],F_SETFL,O_NONBLOCK) == -1 || fcntl(pipefd[0],F_SETFD,FD_CLOEXEC) == -1 ||
        fcntl(pipefd[1],F_SETFD,FD_CLOEXEC) == -1) {
        close(pipefd[0]); close(pipefd[1]); message_ = "Cannot configure scraper output"; return false;
    }
    pid_ = fork();
    if (pid_ == 0) {
        close(pipefd[0]);
        if (dup2(pipefd[1],STDOUT_FILENO) < 0 || dup2(pipefd[1],STDERR_FILENO) < 0) _exit(127);
        close(pipefd[1]);
        execv(argv[0],argv.data());
        _exit(127);
    }
    close(pipefd[1]);
    if (pid_ < 0) { close(pipefd[0]); message_ = "Cannot start scraper"; return false; }
    output_ = pipefd[0]; buffer_.clear(); candidates_.clear(); result_ = false; updated_ = false; success_=false;
    message_ = clearing_?"Clearing metadata...":"Preparing Libretro scrape...";
    return true;
}

bool ScrapeJob::poll()
{
    if (!running()) return false;
    bool changed = false;
    int status=0;
    const auto exited=waitpid(pid_,&status,WNOHANG);
    char chunk[4096]; ssize_t count;
    while ((count=read(output_,chunk,sizeof(chunk))) > 0) {
        buffer_.append(chunk,static_cast<std::size_t>(count));
        if (buffer_.size() > 8192) { buffer_.clear(); continue; }
        std::size_t end;
        while ((end=buffer_.find('\n')) != std::string::npos) {
            const auto line=buffer_.substr(0,end); buffer_.erase(0,end+1);
            std::istringstream input(line); std::string type; input >> type;
            if (type=="PROGRESS") {
                unsigned done=0,total=0;
                if (input >> done >> total) message_=std::string(clearing_?"Clearing: ":"Scraping: ")+std::to_string(done)+" / "+std::to_string(total);
            } else if(type=="CANDIDATE" && line.size()>10 && candidates_.size()<30){
                candidates_.push_back(line.substr(10));
            } else if (type=="RESULT") {
                unsigned matched=0,unmatched=0,failed=0;
                if (input >> matched >> unmatched >> failed) {
                    success_=failed==0;
                    updated_=matched>0;
                    message_=std::string(clearing_?"Cleared ":"Matched ")+std::to_string(matched)+" | Unmatched "+std::to_string(unmatched)+" | Failed "+std::to_string(failed);
                    unsigned skipped=0;
                    if (input >> skipped) message_+=" | Skipped "+std::to_string(skipped);
                    result_=true;
                }
            } else if (type=="UPDATED" && result_) {
                unsigned updated=0;if(input>>updated && updated==1)updated_=true;
            } else if (type=="ARTWORK" && result_ && !clearing_) {
                unsigned available=0,missing=0;
                if(input>>available>>missing)
                    message_+="\nCovers "+std::to_string(available)+" | Without artwork "+std::to_string(missing);
            } else if (type=="SCREENSCRAPER" && result_) {
                unsigned downloaded=0;
                if(input>>downloaded)message_+="\nScreenScraper: "+std::to_string(downloaded);
            } else if (type=="ERROR") { message_=line.substr(6); result_=true; }
            changed=true;
        }
    }
    if (exited==pid_ || (exited<0 && errno==ECHILD)) {
        if (!result_) message_=exited==pid_ && WIFEXITED(status) && WEXITSTATUS(status)==0 ? "Scrape completed" : "Scraper stopped or unavailable";
        if (exited!=pid_ || !WIFEXITED(status) || WEXITSTATUS(status)!=0) success_=false;
        pid_=-1; close(output_); output_=-1; changed=true;
    }
    return changed;
}

void ScrapeJob::cancel()
{
    if (running()) { kill(pid_,SIGTERM); message_="Cancelling scrape..."; }
}

void ScrapeJob::stop()
{
    if (!running()) return;
    cancel();
    for (int i=0;i<20 && running();++i) { poll(); if (running()) usleep(25000); }
    if (running()) {
        kill(pid_,SIGKILL);
        while (waitpid(pid_,nullptr,0)<0 && errno==EINTR) {}
        pid_=-1;
    }
    if (output_>=0) { close(output_); output_=-1; }
}
