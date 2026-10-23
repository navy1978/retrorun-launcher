#include "RuntimeControls.h"
#include "../core-manager/InputMappings.h"
#include "../core-manager/runtime-config/config/config_file.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <algorithm>
#include <stdexcept>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
namespace runtime_controls {
namespace {
std::string read(const std::filesystem::path& path){
    const int fd=open(path.c_str(),O_RDONLY|O_NONBLOCK|O_NOFOLLOW|O_CLOEXEC);struct stat info{};
    if(fd<0 || fstat(fd,&info) || !S_ISREG(info.st_mode) || info.st_size>1024*1024){if(fd>=0)close(fd);throw std::runtime_error("Runtime configuration unavailable");}
    std::string result;char buffer[4096];ssize_t count;
    while((count=::read(fd,buffer,sizeof(buffer)))>0){result.append(buffer,count);if(result.size()>1024*1024){close(fd);throw std::runtime_error("Runtime configuration is too large");}}
    close(fd);if(count<0)throw std::runtime_error("Cannot read runtime configuration");return result;
}
bool owned(const std::string& key){return std::any_of(runtime_input::mappings.begin(),runtime_input::mappings.end(),[&](const auto& item){return key==item.key;});}
}
void handle(pugi::xml_node result,const std::map<std::string,std::string>& args){
    const auto path=std::filesystem::path(args.at("--config"));const auto original=read(path);std::string text=original;
    const auto operation=args.at("--operation");
    if(operation=="controls-set" || operation=="controls-reset"){
        const bool reset=operation=="controls-reset";const auto key=reset?std::string():args.at("--key"),value=reset?std::string():args.at("--value");
        if(!reset && (!owned(key) || (!value.empty() && std::none_of(runtime_input::buttons.begin(),runtime_input::buttons.end(),[&](const char* button){return value==button;}))))throw std::runtime_error("Invalid controller mapping");
        std::istringstream lines(original);std::string line; text.clear();
        while(std::getline(lines,line)){
            std::istringstream one(line);const auto parsed=rr::config::parse(one);bool replace=false;
            for(const auto& item:parsed.values)if(reset?owned(item.first):item.first==key)replace=true;
            if(!replace)text+=line+'\n';
        }
        if(!reset && !value.empty())text+=key+" = "+rr::config::encodeValue(value)+"\n";
        if(read(path)!=original)throw std::runtime_error("Runtime settings changed; try again");
        auto temporary=path.string()+".XXXXXX";const int fd=mkstemp(temporary.data());if(fd<0)throw std::runtime_error("Cannot save controller mapping");
        bool ok=true;std::size_t done=0;
        while(done<text.size()){const auto count=write(fd,text.data()+done,text.size()-done);if(count<0 && errno==EINTR)continue;if(count<=0){ok=false;break;}done+=count;}
        if(fsync(fd))ok=false;close(fd);if(ok && rename(temporary.c_str(),path.c_str()))ok=false;unlink(temporary.c_str());
        if(!ok)throw std::runtime_error("Cannot save controller mapping");
    }else if(operation!="controls-status")throw std::runtime_error("Unsupported controller operation");
    std::istringstream input(text);const auto values=rr::config::parse(input).values;
    for(const auto& definition:runtime_input::mappings){
        auto item=result.append_child("mapping");item.append_attribute("key")=definition.key;item.append_attribute("label")=definition.label;
        const auto found=values.find(definition.key);item.append_attribute("value")=found==values.end()?"":found->second.c_str();
    }
    for(const auto* button:runtime_input::buttons)result.append_child("choice").append_attribute("value")=button;
}
}
