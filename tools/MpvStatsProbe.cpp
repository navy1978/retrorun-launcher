// Read-only IPC snapshot for explicit device QA; no playback control commands.
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <cstring>
#include <iostream>
#include <string>
#include <cerrno>
int main(int argc,char** argv){
 if(argc!=2 || std::strlen(argv[1])>=sizeof(sockaddr_un::sun_path))return 2;
 const int fd=socket(AF_UNIX,SOCK_STREAM,0);if(fd<0)return 3;
 timeval timeout{2,0};setsockopt(fd,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));setsockopt(fd,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout));
 sockaddr_un address{};address.sun_family=AF_UNIX;std::strcpy(address.sun_path,argv[1]);if(connect(fd,reinterpret_cast<sockaddr*>(&address),sizeof(address))){close(fd);return 4;}
 const char* names[]={"time-pos","hwdec-current","video-codec","container-fps","estimated-vf-fps","frame-drop-count","decoder-frame-drop-count","avsync","audio-codec-name","audio-params","mute","volume","paused-for-cache"};
 std::string requests;int id=0;for(const auto* name:names)requests+="{\"command\":[\"get_property\",\""+std::string(name)+"\"],\"request_id\":"+std::to_string(++id)+"}\n";
 std::size_t offset=0;while(offset<requests.size()){const auto n=send(fd,requests.data()+offset,requests.size()-offset,MSG_NOSIGNAL);if(n<0 && errno==EINTR)continue;if(n<=0){close(fd);return 5;}offset+=n;}
 std::string pending;int replies=0;char buffer[4096];while(replies<id){const auto n=recv(fd,buffer,sizeof(buffer),0);if(n<0 && errno==EINTR)continue;if(n<=0 || pending.size()+n>32768){close(fd);return 6;}pending.append(buffer,n);std::size_t end;while((end=pending.find('\n'))!=std::string::npos){auto line=pending.substr(0,end);pending.erase(0,end+1);if(line.find("\"request_id\"")!=std::string::npos){std::cout<<line<<'\n';++replies;}}}
 close(fd);return 0;
}
