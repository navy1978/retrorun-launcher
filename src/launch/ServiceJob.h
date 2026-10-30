#pragma once
#include <filesystem>
#include <string>
#include <vector>
#include <chrono>
#include <sys/types.h>
#include <cstdint>

// Bounded on-demand IPC. Secrets travel over stdin, never argv or temporary files.
// No worker daemon/thread and no shell; poll is nonblocking on the SDL thread.
class ServiceJob {
public:
    ~ServiceJob(){stop();}
    bool start(const std::filesystem::path& program,std::vector<std::string> arguments,
               const std::string& secret={},unsigned timeoutSeconds=30,bool processGroup=false,bool streamProgress=false,bool interactive=false);
    bool poll();
    bool send(const std::string& message);
    const std::string& event()const{return event_;}
    std::uint64_t eventRevision()const{return eventRevision_;}
    std::uint64_t transferRate()const{return rate_;}
    void stop();
    bool running()const{return pid_>0;}
    bool succeeded()const{return complete_ && success_;}
    const std::string& response()const{return response_;}
    std::uint64_t transferred()const{return bytes_;}
    std::uint64_t transferTotal()const{return total_;}
    const std::string& error()const{return error_;}
private:
    pid_t pid_=-1;
    int output_=-1,input_=-1,status_=0;
    bool group_=false,progress_=false;
    std::uint64_t bytes_=0,total_=0,rate_=0,eventRevision_=0;
    bool exited_=false,eof_=false,complete_=false,success_=false;
    std::string response_,error_,event_;
    std::chrono::steady_clock::time_point deadline_;
};
