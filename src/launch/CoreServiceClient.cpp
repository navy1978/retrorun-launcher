#include <algorithm>
#include "CoreServiceClient.h"
#include <pugixml.hpp>
#include <chrono>
#include <stdexcept>
#include <cerrno>
#include <csignal>
#include <fcntl.h>
#include <poll.h>
#include <sys/wait.h>
#include <unistd.h>

bool CoreServiceClient::available()const{return access(executable_.c_str(),X_OK)==0;}

CoreSelection CoreServiceClient::query(const std::string& operation,const std::string& system,const std::string& rom,const CoreChoice& choice,const std::string& key,const std::string& value,int resumeSlot,bool firmwareAcknowledged,const std::string& resumeState)const{
    if(!available())throw std::runtime_error("Core service unavailable");
    std::vector<std::string> arguments{executable_.string(),"--operation",operation,"--systems",systems_.string(),"--preferences",preferences_.string(),"--system",system};
    if(!rom.empty())arguments.insert(arguments.end(),{"--rom",rom});
    if(operation=="set")arguments.insert(arguments.end(),{"--core",choice.core,"--source",choice.source});
    if(operation=="set-setting" || operation=="set-global")arguments.insert(arguments.end(),{"--key",key,"--value",value});
    if(operation=="prepare")arguments.insert(arguments.end(),{"--resume-slot",std::to_string(resumeSlot),"--firmware-ack",firmwareAcknowledged?"true":"false"});
    if(operation=="prepare" && !resumeState.empty())arguments.insert(arguments.end(),{"--resume-state",resumeState});
    std::vector<char*> argv;for(auto& arg:arguments)argv.push_back(arg.data());argv.push_back(nullptr);
    int pipes[2];if(pipe(pipes))throw std::runtime_error("Cannot open core service pipe");
    if(fcntl(pipes[0],F_SETFL,O_NONBLOCK)<0 || fcntl(pipes[0],F_SETFD,FD_CLOEXEC)<0 || fcntl(pipes[1],F_SETFD,FD_CLOEXEC)<0){close(pipes[0]);close(pipes[1]);throw std::runtime_error("Cannot configure core service pipe");}
    const pid_t child=fork();
    if(child==0){close(pipes[0]);if(dup2(pipes[1],STDOUT_FILENO)<0)_exit(127);close(pipes[1]);execv(argv[0],argv.data());_exit(127);}
    close(pipes[1]);
    if(child<0){close(pipes[0]);throw std::runtime_error("Cannot start core service");}
    std::string data;int status=0;bool exited=false,eof=false;
    // Explicit resume can stream and migrate a legacy state on a slow SD card.
    // Ordinary list/settings queries retain the existing short deadline.
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(operation=="prepare" && resumeSlot>0?15:2);
    try{
        while(!exited || !eof){
            if(std::chrono::steady_clock::now()>=deadline)throw std::runtime_error("Core service timed out");
            char buffer[4096];ssize_t count;
            do{
                count=read(pipes[0],buffer,sizeof(buffer));
                if(count>0){data.append(buffer,static_cast<std::size_t>(count));if(data.size()>512*1024)throw std::runtime_error("Core service response limit exceeded");}
            }while(count>0 || (count<0 && errno==EINTR));
            if(count==0)eof=true;
            else if(errno!=EAGAIN && errno!=EWOULDBLOCK)throw std::runtime_error("Cannot read core service response");
            if(!exited){const auto result=waitpid(child,&status,WNOHANG);if(result==child)exited=true;else if(result<0 && errno!=EINTR)throw std::runtime_error("Cannot wait for core service");}
            if(!exited || !eof){pollfd fd{pipes[0],POLLIN,0};poll(eof?nullptr:&fd,eof?0:1,10);}
        }
        close(pipes[0]);
    }catch(...){close(pipes[0]);if(!exited){kill(child,SIGKILL);while(waitpid(child,nullptr,0)<0 && errno==EINTR){}}throw;}
    pugi::xml_document document;
    if(!document.load_buffer(data.data(),data.size()))throw std::runtime_error("Invalid core service response");
    const auto root=document.child("coreSelection");
    if(!root)throw std::runtime_error("Missing core service response");
    if(*root.attribute("error").value())throw std::runtime_error(root.attribute("error").value());
    if(!WIFEXITED(status) || WEXITSTATUS(status)!=0)throw std::runtime_error("Core service failed");
    CoreSelection result;result.path=root.attribute("path").value();result.warning=root.attribute("warning").value();
    result.config=root.attribute("config").value();
    result.recommendedState=root.attribute("recommendedState").value();
    result.recommendedSlot=root.attribute("recommendedSlot").as_int();
    for(auto item:root.children("state")){
        StateSlot state{item.attribute("slot").as_int(),item.attribute("timestamp").as_ullong(),item.attribute("preview").value()};
        state.compatibility=item.attribute("compatibility").as_string("unknown");
        if(state.compatibility!="unknown" && state.compatibility!="compatible" && state.compatibility!="incompatible")throw std::runtime_error("Invalid save-state compatibility");
        state.id=item.attribute("id").value();state.core=item.attribute("core").value();state.coreLabel=item.attribute("coreLabel").value();state.coreIdentity=item.attribute("coreIdentity").value();
        if(!state.id.empty() && (state.id.size()!=16 || state.id.find_first_not_of("0123456789abcdef")!=std::string::npos))throw std::runtime_error("Invalid save-state ID");
        if(std::any_of(result.states.begin(),result.states.end(),[&](const StateSlot& previous){return state.id.empty()?previous.slot==state.slot:previous.id==state.id;}))throw std::runtime_error("Duplicate save-state slot");
        if(state.slot<1 || state.slot>4 || result.states.size()>=128 || (!state.preview.empty() && !state.preview.is_absolute()))throw std::runtime_error("Invalid save-state response");
        result.states.push_back(std::move(state));
    }
    for(auto item:root.children("option"))result.choices.push_back({item.attribute("core").value(),item.attribute("source").value(),item.attribute("label").value(),item.attribute("active").as_bool()});
    for(auto item:root.children("setting")){
        RuntimeSetting setting;setting.category=item.attribute("category").value();if(setting.category.size()>4096)throw std::runtime_error("Core category limit exceeded");setting.description=item.attribute("description").value();if(setting.description.size()>4096)throw std::runtime_error("Core description limit exceeded");setting.key=item.attribute("key").value();setting.label=item.attribute("label").value();setting.value=item.attribute("value").value();setting.origin=item.attribute("origin").value();setting.overridden=item.attribute("overridden").as_bool();
        setting.display=item.attribute("display").value();setting.positive=item.attribute("positive").as_bool();
        setting.group=item.attribute("group").value();
        for(auto value:item.children("choice"))setting.choices.push_back({value.attribute("value").value(),value.attribute("label").value(),value.attribute("active").as_bool(),value.attribute("display").value()});
        result.settings.push_back(std::move(setting));
    }
    if(operation=="prepare"){
        result.chooseState=root.attribute("chooseState").as_bool();
        const auto launch=root.child("launch");
        if(result.chooseState){if(result.states.empty() || launch)throw std::runtime_error("Invalid state-choice response");}
        else{
            if(!launch)throw std::runtime_error("Missing prepared launch response");
            LaunchRequest request;request.workingDirectory=launch.attribute("directory").value();
            request.corePath=launch.attribute("core").value();request.systemDirectory=launch.attribute("systemDirectory").value();
            for(auto argument:launch.children("arg")){
                const std::string value=argument.attribute("value").value();
                if(value.size()>8192 || request.arguments.size()>=256)throw std::runtime_error("Invalid prepared launch arguments");
                request.arguments.push_back(value);
            }
            if(request.arguments.empty() || !std::filesystem::path(request.arguments.front()).is_absolute() || !request.workingDirectory.is_absolute() || !request.corePath.is_absolute() || !request.systemDirectory.is_absolute())throw std::runtime_error("Invalid prepared launch paths");
            result.launch=std::move(request);
            if(const auto warning=root.child("firmware")){
                FirmwareWarning info{warning.attribute("required").as_bool(),warning.attribute("directory").value(),warning.attribute("expected").value()};
                if(!info.directory.is_absolute() || info.expected.empty())throw std::runtime_error("Invalid firmware response");
                result.firmware=std::move(info);
            }
        }
    }
    if(operation=="resolve" && (!result.path.is_absolute() || result.path.empty()))throw std::runtime_error("Core service returned an invalid core path");
    if(!result.config.empty() && !result.config.is_absolute())throw std::runtime_error("Core service returned an invalid configuration path");
    return result;
}
