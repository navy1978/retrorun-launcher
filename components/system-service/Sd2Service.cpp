#include "Sd2Service.h"
#include "StorageWriteLock.h"
#include <cerrno>
#include <algorithm>
#include <stdexcept>
#include <vector>
#include <fcntl.h>
#include <unistd.h>
#include <sys/wait.h>
namespace sd2_service {
void handle(pugi::xml_node result,const std::map<std::string,std::string>& arguments){
    const auto get=[&](const char* key){const auto found=arguments.find(key);return found==arguments.end()?std::string{}:found->second;};
    const auto operation=get("--operation");
    // The same writer lock already used by File Manager/Backup protects SD2
    // preparation from concurrent root-level service operations.
    struct Lock{int fd=-1;~Lock(){if(fd>=0)close(fd);}} lock;
    std::vector<std::string> values{"/usr/lib/retrorun-os/retrorun-sd2"};
    if(operation=="sd2-probe")values.push_back("--probe");
    else if(operation=="sd2-format"){lock.fd=storageWriteLock();values.insert(values.end(),{"--format",get("--token")});}
    else if(operation=="sd2-mount"){lock.fd=storageWriteLock();values.insert(values.end(),{"--mount-read-only",get("--token"),get("--partition")});}
    else throw std::runtime_error("Unsupported SD2 request");
    int pipes[2];if(pipe(pipes))throw std::runtime_error("Cannot start SD2 service");
    const auto child=fork();
    if(child<0){close(pipes[0]);close(pipes[1]);throw std::runtime_error("Cannot start SD2 service");}
    if(!child){close(pipes[0]);dup2(pipes[1],STDOUT_FILENO);close(pipes[1]);
        std::vector<char*> argv;for(auto& value:values)argv.push_back(value.data());argv.push_back(nullptr);
        execv(argv.front(),argv.data());_exit(127);
    }
    close(pipes[1]);std::string output;char bytes[2048];ssize_t count;
    while((count=read(pipes[0],bytes,sizeof bytes))!=0){
        if(count<0){if(errno==EINTR)continue;break;}
        if(output.size()<32768)output.append(bytes,std::min<std::size_t>(count,32768-output.size()));
    }
    close(pipes[0]);int status=0;while(waitpid(child,&status,0)<0&&errno==EINTR){}
    pugi::xml_document document;if(!document.load_buffer(output.data(),output.size()))throw std::runtime_error("SD2 service unavailable or invalid response");
    const auto response=document.document_element();
    if(*response.attribute("error").value())throw std::runtime_error(response.attribute("error").value());
    if(!WIFEXITED(status)||WEXITSTATUS(status))throw std::runtime_error("SD2 request failed");
    for(auto attribute:response.attributes())result.append_attribute(attribute.name())=attribute.value();
    for(auto node:response.children())result.append_copy(node);
}
}
