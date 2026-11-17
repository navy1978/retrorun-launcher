#pragma once
#include <SDL.h>
#include <fstream>
#include <string>
#ifdef __linux__
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <cstring>
#include <cstdio>
#include <cstddef>
#endif
// P/M has a separate PWM motor, not USB force feedback. The hardware daemon
// owns its bounded pulse timer, even while the GUI is blocked or in a game.
class PwmRumble {
    int socket_=-1;
public:
    PwmRumble()=default;PwmRumble(const PwmRumble&)=delete;PwmRumble& operator=(const PwmRumble&)=delete;
    ~PwmRumble(){shutdown();}
    bool initialize(const std::string& endpoint="retrorun-pwm-rumble",const std::string& model="/proc/device-tree/model"){
        shutdown();
#ifdef __linux__
        std::ifstream in(model);std::string name;std::getline(in,name,'\0');
        if(name!="Anbernic RG351P" && name!="Anbernic RG351M")return false;
        sockaddr_un address{};address.sun_family=AF_UNIX;
        if(endpoint.empty() || endpoint.size()+1>sizeof(address.sun_path))return false;
        std::memcpy(address.sun_path+1,endpoint.data(),endpoint.size());
        socket_=::socket(AF_UNIX,SOCK_DGRAM|SOCK_NONBLOCK|SOCK_CLOEXEC,0);
        if(socket_<0)return false;
        if(::connect(socket_,reinterpret_cast<sockaddr*>(&address),offsetof(sockaddr_un,sun_path)+1+endpoint.size())!=0){::close(socket_);socket_=-1;return false;}
        return true;
#else
        (void)endpoint;(void)model;return false;
#endif
    }
    bool supported()const{return socket_>=0;}
    bool pulse(Uint32,Uint16 strength,Uint32 duration){
#ifdef __linux__
        if(!supported())return false;
        char message[64];const int size=std::snprintf(message,sizeof(message),"RRPWM1 %u %u",unsigned(duration),unsigned(strength));
        return ::send(socket_,message,size,MSG_DONTWAIT|MSG_NOSIGNAL)==size;
#else
        (void)strength;(void)duration;return false;
#endif
    }
    void stop(){if(supported())pulse(0,0,0);}
    void shutdown(){
#ifdef __linux__
        if(socket_>=0){stop();::close(socket_);socket_=-1;}
#endif
    }
};
