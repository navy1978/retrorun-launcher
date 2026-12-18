#include "platform/VolumeFeedback.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#ifdef __linux__
#include <cstring>
#include <ctime>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#endif

static void require(bool value, const char* message) { if (!value) throw std::runtime_error(message); }
int main()
{
    try {
        VolumeFeedback receiver;
        require(!receiver.takeLatest(),"Closed receiver produced a value");
#ifdef __linux__
        auto name=(std::filesystem::temp_directory_path()/"retrorun-volume-XXXXXX").string();
        require(mkdtemp(name.data())!=nullptr,"Cannot create socket fixture");
        struct Cleanup { std::filesystem::path path; ~Cleanup(){std::error_code error;std::filesystem::remove_all(path,error);} } cleanup{name};
        const auto path=name+"/volume.sock";
        require(receiver.open(path),"Cannot open volume receiver");
        require(!receiver.takeLatest(),"Empty receiver should return immediately");
        VolumeFeedback competing;
        require(!competing.open(path),"Receiver stole a live socket");
        sockaddr_un address{};address.sun_family=AF_UNIX;
        std::memcpy(address.sun_path,path.c_str(),path.size()+1);
        const int sender=socket(AF_UNIX,SOCK_DGRAM|SOCK_CLOEXEC,0);
        require(sender>=0,"Cannot open sender");
        auto send=[&](const std::string& message) {
            require(sendto(sender,message.data(),message.size(),0,reinterpret_cast<sockaddr*>(&address),sizeof(address))==static_cast<ssize_t>(message.size()),"Notification failed");
        };
        timespec now{};clock_gettime(CLOCK_MONOTONIC,&now);
        const auto tick=static_cast<unsigned long long>(now.tv_sec)*1000+now.tv_nsec/1000000;
        auto message=[&](int level) {return "RRV1 "+std::to_string(level)+" "+std::to_string(tick);};
        send(message(23));send(message(45));send(message(100));
        require(receiver.takeLatest()==100,"Receiver did not coalesce to latest level");
        send(message(100));require(receiver.takeLatest()==100,"Limit/repeated key feedback was suppressed");
        bool hitLimit=false;
        send(message(0));require(receiver.takeLatest(&hitLimit)==0 && !hitLimit,"Reaching zero triggered the limit");
        send(message(0)+" !");require(receiver.takeLatest(&hitLimit)==0 && hitLimit,"Lower limit feedback was lost");
        send(message(100)+" !");require(receiver.takeLatest(&hitLimit)==100 && hitLimit,"Upper limit feedback was lost");
        send(message(95));require(receiver.takeLatest(&hitLimit)==95 && !hitLimit,"Limit feedback survived the next adjustment");
        for(const auto& invalid:{message(-1),message(101),std::string("RRV2 50 ")+std::to_string(tick),
                message(40)+" junk",message(30)+" !",std::string("RRV1 40 ")+std::to_string(tick+10000),
                std::string("RRV1 40 ")+std::to_string(tick-5000),
                std::string("RRV1 40 999999999999999999999999999999999"),std::string(100,'x'),
                message(50)+std::string("\0junk",5)}) {
            send(invalid);require(!receiver.takeLatest(),"Malformed/stale notification accepted");
        }
        close(sender);
        receiver.close();receiver.close();
        require(!std::filesystem::exists(path),"Socket path survived clean shutdown");
        require(receiver.open(path),"Receiver did not reopen after game-style shutdown");
        require(!receiver.takeLatest(),"Old notifications replayed after reopen");
        receiver.close();
        std::ofstream(path)<<"keep";
        require(!receiver.open(path) && std::filesystem::file_size(path)==4,"Ordinary file was removed");
        require(!receiver.open(std::string(200,'x')),"Overlong socket path accepted");
        std::cout<<"Volume IPC: queue, limits, malformed/stale messages, ownership and lifetime passed\n";
#else
        require(!receiver.open(),"Unsupported platform should use optional stub");
        require(!receiver.takeLatest(),"Stub fabricated a volume level");
        std::cout<<"Portable volume stub passed\n";
#endif
    } catch(const std::exception& error) {std::cerr<<error.what()<<'\n';return 1;}
}
