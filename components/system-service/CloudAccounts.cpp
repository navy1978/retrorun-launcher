#include "CloudAccounts.h"
#include "BackupEvents.h"
#include "BackupLog.h"
#include "StorageWriteLock.h"
#include <openssl/evp.h>
#include <openssl/rand.h>
#include <algorithm>
#include <array>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <map>
#include <memory>
#include <chrono>
#include <thread>
#include <cerrno>
#include <cstring>
#include <poll.h>
#include <fcntl.h>
#include <net/if.h>
#include <ifaddrs.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/prctl.h>
#endif
namespace cloud {
namespace {
namespace fs=std::filesystem;
struct Provider{const char* id;const char* label;bool oauth;};
constexpr Provider providers[]={{"drive","Google Drive",true},{"dropbox","Dropbox",true},{"onedrive","OneDrive",true},{"webdav","WebDAV",false},{"sftp","SFTP",false}};
std::string arg(const std::map<std::string,std::string>& args,const char* name){auto it=args.find(name);return it==args.end()?std::string{}:it->second;}
std::string read(const fs::path& path){
 int fd=open(path.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC);struct stat st{};
 if(fd<0 || fstat(fd,&st) || !S_ISREG(st.st_mode) || st.st_size>1024*1024){if(fd>=0)close(fd);throw Error("configuration","Cloud settings are unavailable.");}
 std::string text;std::array<char,8192> bytes{};ssize_t n;
 while((n=::read(fd,bytes.data(),bytes.size()))>0){text.append(bytes.data(),n);if(text.size()>1024*1024){close(fd);throw Error("configuration","Cloud settings are too large.");}}
 close(fd);if(n<0)throw Error("configuration","Cannot read cloud settings.");return text;
}
void save(const fs::path& path,const std::string& text){
 auto pattern=(path.parent_path()/".cloud-write-XXXXXX").string();int fd=mkstemp(pattern.data());if(fd<0)throw Error("storage","Cannot save cloud settings.");
 bool ok=fchmod(fd,0600)==0;std::size_t used=0;
 while(ok && used<text.size()){auto n=::write(fd,text.data()+used,text.size()-used);if(n<0 && errno==EINTR)continue;if(n<=0)ok=false;else used+=n;}
 if(ok)ok=fsync(fd)==0;close(fd);
 if(ok)ok=rename(pattern.c_str(),path.c_str())==0;
 if(!ok){unlink(pattern.c_str());throw Error("storage","Cannot save cloud settings.");}
 const int parent=open(path.parent_path().c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC);if(parent>=0){fsync(parent);close(parent);}
}
std::string randomId(){unsigned char bytes[12];if(RAND_bytes(bytes,sizeof(bytes))!=1)throw Error("configuration","Cannot prepare account connection.");std::ostringstream s;for(auto b:bytes)s<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(b);return s.str();}
const Provider* provider(const std::string& id){for(const auto& p:providers)if(id==p.id)return &p;return nullptr;}
bool label(const std::string& text){return !text.empty() && text.size()<=80 && service_text::validUtf8(text) && std::none_of(text.begin(),text.end(),[](unsigned char c){return c<32 || c==127;});}
pugi::xml_document labels(const fs::path& config){pugi::xml_document d;const auto path=config.parent_path()/"cloud-accounts.xml";std::error_code e;if(fs::is_regular_file(fs::symlink_status(path,e)) && fs::file_size(path,e)<65536)d.load_file(path.c_str());if(!d.child("accounts"))d.append_child("accounts");return d;}
void remember(const fs::path& config,const std::string& remote,const std::string& name,int connected){
 auto d=labels(config);auto root=d.child("accounts");pugi::xml_node entry;
 for(auto n:root.children("account"))if(remote==n.attribute("id").value()){entry=n;break;}
 if(!entry){entry=root.append_child("account");entry.append_attribute("id")=remote.c_str();}
 if(!name.empty()){if(!entry.attribute("name"))entry.append_attribute("name");entry.attribute("name")=name.c_str();}
 if(connected>=0){if(!entry.attribute("connected"))entry.append_attribute("connected");entry.attribute("connected")=connected!=0;}
 std::ostringstream text;d.save(text);save(config.parent_path()/"cloud-accounts.xml",text.str());
}
std::string localAddress(){ifaddrs* list=nullptr;if(getifaddrs(&list))return {};std::string value;
 for(auto* item=list;item;item=item->ifa_next){if(!item->ifa_addr || !(item->ifa_flags&IFF_UP) || (item->ifa_flags&IFF_LOOPBACK) || item->ifa_addr->sa_family!=AF_INET)continue;
  char buffer[INET_ADDRSTRLEN];auto* in=reinterpret_cast<sockaddr_in*>(item->ifa_addr);if(inet_ntop(AF_INET,&in->sin_addr,buffer,sizeof(buffer))){value=buffer;break;}}
 freeifaddrs(list);return value;
}
// A loopback-only convenience URL. It redirects to rclone's existing auth
// server through the same SSH tunnel; it never receives/exchanges OAuth tokens.
class PairingPage {
 int fd_=-1;std::string url_;
public:
 explicit PairingPage(std::string url):url_(std::move(url)){
  if(url_.rfind("http://127.0.0.1:53682/auth?state=",0)!=0 || url_.find_first_of("\r\n ")!=std::string::npos)throw Error("configuration","Account authorization is unavailable.");
  fd_=socket(AF_INET,SOCK_STREAM,0);if(fd_<0)throw Error("configuration","Cannot open account pairing.");
  int one=1;setsockopt(fd_,SOL_SOCKET,SO_REUSEADDR,&one,sizeof(one));fcntl(fd_,F_SETFD,FD_CLOEXEC);
  sockaddr_in address{};address.sin_family=AF_INET;address.sin_addr.s_addr=htonl(INADDR_LOOPBACK);address.sin_port=htons(53683);
  if(bind(fd_,reinterpret_cast<sockaddr*>(&address),sizeof(address)) || listen(fd_,2)){close(fd_);fd_=-1;throw Error("configuration","Account pairing is already in use. Try again.");}
  fcntl(fd_,F_SETFL,O_NONBLOCK);
 }
 ~PairingPage(){if(fd_>=0)close(fd_);}
 void poll(){int client=accept(fd_,nullptr,nullptr);if(client<0)return;
  timeval timeout{1,0};setsockopt(client,SOL_SOCKET,SO_RCVTIMEO,&timeout,sizeof(timeout));setsockopt(client,SOL_SOCKET,SO_SNDTIMEO,&timeout,sizeof(timeout));
  char data[1024];auto n=recv(client,data,sizeof(data),0);std::string request=n>0?std::string(data,n):"";
  auto response=request.rfind("GET / HTTP/",0)==0?"HTTP/1.1 302 Found\r\nLocation: "+url_+"\r\nCache-Control: no-store\r\nContent-Length: 0\r\nConnection: close\r\n\r\n":std::string("HTTP/1.1 404 Not Found\r\nContent-Length: 0\r\nConnection: close\r\n\r\n");
#ifdef MSG_NOSIGNAL
  send(client,response.data(),response.size(),MSG_NOSIGNAL);
#else
  int one=1;setsockopt(client,SOL_SOCKET,SO_NOSIGPIPE,&one,sizeof(one));send(client,response.data(),response.size(),0);
#endif
  close(client);
 }
};
std::string answer(const std::function<void()>& tick={}){
 const auto deadline=std::chrono::steady_clock::now()+std::chrono::minutes(10);
 while(std::chrono::steady_clock::now()<deadline){if(tick)tick();pollfd fd{STDIN_FILENO,POLLIN,0};int ready=::poll(&fd,1,250);
  if(ready>0){std::string line;if(!std::getline(std::cin,line))throw Error("cancelled","Account connection cancelled.");
   if(line.size()>4095)throw Error("configuration","Invalid account response.");pugi::xml_document d;
   if(!d.load_string(line.c_str()) || !d.child("answer"))throw Error("configuration","Invalid account response.");return d.child("answer").attribute("value").value();}
 }throw Error("timeout","Account connection timed out. Try again.");
}
void connectBrowser(RcloneApi& api,const std::string& remote,const Provider& p,bool existing){
 const auto params="{\"config_is_local\":\"true\",\"config_auth_no_browser\":\"true\",\"config_refresh_token\":\"true\""+std::string(p.id==std::string("drive") && !existing?",\"scope\":\"drive.file\"":"")+"}";
 auto payload="{\"name\":"+ServiceJson::quote(remote)+",\"parameters\":"+params+",\"opt\":{\"nonInteractive\":true},\"_async\":true";
 if(!existing)payload+=",\"type\":"+ServiceJson::quote(p.id);payload+='}';
 std::string method=existing?"config/update":"config/create";std::unique_ptr<PairingPage> page;bool shown=false;
 for(int step=0;step<24;++step){
  auto job=api.call(method,payload);auto output=api.waitJob(job.number("jobid"),[&]{
   const auto status=api.call("config/oauthstatus");if(status.get("status")=="running"){
    if(!page)page=std::make_unique<PairingPage>(status.get("authUrl"));page->poll();
    if(!shown){shown=true;const auto ip=localAddress();if(ip.empty())throw Error("network","Connect the console to Wi-Fi before adding this account.");
     pugi::xml_document d;auto e=d.append_child("event");e.append_attribute("stage")="browser";e.append_attribute("label")=p.label;
     e.append_attribute("command")=("ssh -N -L 53682:127.0.0.1:53682 -L 53683:127.0.0.1:53683 root@"+ip).c_str();
     e.append_attribute("url")="http://127.0.0.1:53683";backup_events::send(e);}
   }
  });
  const auto state=output.get("State");if(state.empty())return;auto option=output.object("Option");const auto name=option.get("Name");std::string result;
  if(name=="config_shared_client_id" || name=="config_is_local" || name=="config_refresh_token")result="true";
  else if(name=="config_team_drive")result="false";
  else{
   if(name=="config_token")throw Error("configuration","This account needs browser authorization on a computer.");
   pugi::xml_document d;auto e=d.append_child("event");e.append_attribute("stage")="choice";
   e.append_attribute("label")=name.find("drive")!=std::string::npos?"Choose storage":"Account setup";
   for(const auto& wrapped:option.array("Examples",128)){
    auto item=wrapped.object("value");auto row=e.append_child("option");row.append_attribute("value")=item.get("Value").c_str();row.append_attribute("label")=item.get("Help").c_str();
   }
   if(!e.child("option")){
    const auto fallback=option.get("Default");if(fallback.empty())throw Error("configuration","This account needs additional setup that is not supported yet.");result=fallback;
   }else{backup_events::send(e);result=answer();}
  }
  method="config/update";payload="{\"name\":"+ServiceJson::quote(remote)+",\"parameters\":"+params+",\"opt\":{\"nonInteractive\":true,\"continue\":true,\"state\":"+ServiceJson::quote(state)+",\"result\":"+ServiceJson::quote(result)+"},\"_async\":true}";
 }
 throw Error("configuration","Account setup needs too many steps. Try again.");
}
std::string hostKeys(const std::string& host,const std::string& port){
 const char* override=std::getenv("RETRORUN_KEYSCAN_EXECUTABLE");const std::string program=override && *override?override:"/usr/bin/ssh-keyscan";
 if(access(program.c_str(),X_OK))throw Error("unavailable","Secure server setup is unavailable in this build.");
 int pipes[2];if(pipe(pipes))throw Error("unavailable","Cannot check server identity.");auto parent=getpid();auto pid=fork();
 if(pid==0){
#ifdef __linux__
  if(prctl(PR_SET_PDEATHSIG,SIGKILL) || getppid()!=parent)_exit(127);
#endif
  dup2(pipes[1],1);close(pipes[0]);close(pipes[1]);int null=open("/dev/null",O_RDWR);dup2(null,0);dup2(null,2);if(null>2)close(null);
  std::vector<std::string> args{program,"-T","5","-p",port,"-t","ed25519,ecdsa,rsa",host};std::vector<char*> argv;for(auto& a:args)argv.push_back(a.data());argv.push_back(nullptr);execv(argv[0],argv.data());_exit(127);
 }
 close(pipes[1]);if(pid<0){close(pipes[0]);throw Error("unavailable","Cannot check server identity.");}
 std::string data;char bytes[2048];ssize_t n;while((n=::read(pipes[0],bytes,sizeof(bytes)))>0){data.append(bytes,n);if(data.size()>16384){kill(pid,SIGKILL);break;}}
 close(pipes[0]);int status=0;while(waitpid(pid,&status,0)<0 && errno==EINTR){}
 if(!WIFEXITED(status) || WEXITSTATUS(status) || data.empty() || data.size()>16384)throw Error("network","Cannot check the server identity. Check the address and try again.");return data;
}
std::string trustedKeys(const std::string& text,const std::string& host,const std::string& port,std::string& fingerprints){
 std::istringstream lines(text);std::string line,out;unsigned count=0;const auto expected=port=="22"?host:"["+host+"]:"+port;
 while(std::getline(lines,line)){
  if(line.empty() || line.front()=='#')continue;std::istringstream fields(line);std::string name,type,key,extra;fields>>name>>type>>key;
  if(name!=expected || (fields>>extra) || key.empty() || key.size()>4096 || ++count>8 ||
     (type!="ssh-ed25519" && type!="ecdsa-sha2-nistp256" && type!="ssh-rsa"))throw Error("host-key","The server returned an invalid identity.");
  std::vector<unsigned char> decoded(key.size());auto length=EVP_DecodeBlock(decoded.data(),reinterpret_cast<const unsigned char*>(key.data()),int(key.size()));
  if(length<=0)throw Error("host-key","The server returned an invalid identity.");for(auto i=key.rbegin();i!=key.rend() && *i=='=';++i)--length;
  unsigned char hash[32];unsigned size=0;EVP_Digest(decoded.data(),length,hash,&size,EVP_sha256(),nullptr);unsigned char encoded[45];EVP_EncodeBlock(encoded,hash,32);
  std::string finger(reinterpret_cast<char*>(encoded));while(!finger.empty() && finger.back()=='=')finger.pop_back();
  if(!fingerprints.empty())fingerprints+='\n';fingerprints+=type+" SHA256:"+finger;out+=line+'\n';
 }
 if(out.empty())throw Error("host-key","The server returned no usable identity.");return out;
}
}
std::string fingerprint(const std::string& bytes){unsigned char out[32];unsigned size=0;if(!EVP_Digest(bytes.data(),bytes.size(),out,&size,EVP_sha256(),nullptr))throw Error("configuration","Cannot identify cloud settings.");std::ostringstream s;for(unsigned char b:out)s<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(b);return s.str();}
std::vector<Account> accounts(RcloneApi& api,const fs::path& config){
 auto names=api.call("config/listremotes").array("remotes");auto saved=labels(config);std::vector<Account> result;std::map<std::string,unsigned> totals,seen;
 for(const auto& n:names){auto remote=n.get("value");if(remote.empty() || remote.size()>128 || remote.find_first_of(":/\\\r\n")!=std::string::npos)continue;
  auto metadata=api.call("config/get","{\"name\":"+ServiceJson::quote(remote)+"}");Account a;a.remote=remote;a.key=fingerprint(remote);a.type=metadata.get("type");
  const auto* p=provider(a.type);a.name=p?p->label:"Cloud storage";++totals[a.type];result.push_back(std::move(a));
 }
 for(auto& a:result){if(totals[a.type]>1)a.name+=" "+std::to_string(++seen[a.type]);
  for(auto entry:saved.child("accounts").children("account"))if(a.remote==entry.attribute("id").value()){
   const auto name=std::string(entry.attribute("name").value());if(label(name))a.name=name;a.connected=entry.attribute("connected").as_bool();break;
  }
 }return result;
}
Account account(RcloneApi& api,const fs::path& config,const std::string& key){for(auto& a:accounts(api,config))if(a.key==key)return a;throw Error("configuration","This cloud account is no longer configured.");}
void handle(pugi::xml_node out,const std::map<std::string,std::string>& args,std::istream& input){
 const auto config=fs::path(arg(args,"--config"));backup_log::configure(config.string());const auto operation=arg(args,"--operation");
 backup_log::write(operation);privateConfig(config);const int locked=storageWriteLock();struct Guard{int fd;~Guard(){close(fd);}}guard{locked};
 if(operation=="cloud-add" || operation=="cloud-reconnect"){
  std::string line;if(!std::getline(input,line) || line.size()>4095)throw Error("configuration","Account details are incomplete.");pugi::xml_document request;
  if(!request.load_string(line.c_str()))throw Error("configuration","Account details are incomplete.");auto form=request.child("account");
  std::string type=form.attribute("provider").value(),remote="retrorun_"+randomId(),friendly=form.attribute("name").value();
  if(operation=="cloud-reconnect"){RcloneApi existing(config);auto a=account(existing,config,arg(args,"--key"));type=a.type;remote=a.remote;friendly=a.name;}
  const auto* p=provider(type);if(!p)throw Error("configuration","This provider cannot be added from the console yet.");if(!label(friendly))friendly=p->label;
  const auto original=read(config);const auto hash=fingerprint(original);
  auto pattern=(fs::temp_directory_path()/"rr-cloud-config-XXXXXX").string();auto* temp=mkdtemp(pattern.data());if(!temp)throw Error("storage","Cannot prepare account setup.");
  fs::path directory=temp;struct Cleanup{fs::path path;~Cleanup(){std::error_code e;fs::remove_all(path,e);}}cleanup{directory};
  const auto candidate=directory/"rclone.conf";save(candidate,original);std::string known;
  {
   RcloneApi api(candidate);
   if(p->oauth)connectBrowser(api,remote,*p,operation=="cloud-reconnect");
   else{
    auto user=std::string(form.attribute("username").value()),password=std::string(form.attribute("password").value());if(user.empty() || user.size()>256 || password.empty() || password.size()>1024)throw Error("configuration","Enter the account name and password.");
    std::string params;
    if(type=="webdav"){
     const std::string address=form.attribute("address").value();if(address.rfind("https://",0)!=0 || address.find_first_of("\r\n@")!=std::string::npos)throw Error("configuration","Enter a secure HTTPS server address.");
     params="{\"url\":"+ServiceJson::quote(address)+",\"vendor\":\"other\",\"user\":"+ServiceJson::quote(user)+",\"pass\":"+ServiceJson::quote(password)+"}";
    }else{
     const std::string host=form.attribute("host").value();auto port=std::string(form.attribute("port").as_string("22"));
     if(host.empty() || host.size()>253 || host.front()=='-' || host.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789.-:")!=std::string::npos || port.empty() || port.find_first_not_of("0123456789")!=std::string::npos || port.size()>5 || std::stoul(port)>65535 || std::stoul(port)==0)throw Error("configuration","Enter a valid server address and port.");
     std::string prints;known=trustedKeys(hostKeys(host,port),host,port,prints);
     pugi::xml_document d;auto event=d.append_child("event");event.append_attribute("stage")="trust";event.append_attribute("label")="Trust this server?";event.append_attribute("fingerprints")=prints.c_str();backup_events::send(event);
     if(answer()!="true")throw Error("cancelled","Account connection cancelled.");save(directory/"known_hosts",known);
     params="{\"host\":"+ServiceJson::quote(host)+",\"port\":"+ServiceJson::quote(port)+",\"user\":"+ServiceJson::quote(user)+",\"pass\":"+ServiceJson::quote(password)+",\"known_hosts_file\":"+ServiceJson::quote((directory/"known_hosts").string())+"}";
    }
    auto job=api.call("config/create","{\"name\":"+ServiceJson::quote(remote)+",\"type\":"+ServiceJson::quote(type)+",\"parameters\":"+params+",\"opt\":{\"nonInteractive\":true,\"obscure\":true},\"_async\":true}");api.waitJob(job.number("jobid"));
    std::fill(password.begin(),password.end(),'\0');
   }
   backup_events::phase("connecting","Testing account connection...");
   auto test=api.call("operations/stat","{\"fs\":"+ServiceJson::quote(remote+":")+",\"remote\":\"\",\"_async\":true}");api.waitJob(test.number("jobid"));
   if(!known.empty()){
    const auto path=config.parent_path()/("known-hosts-"+fingerprint(remote+"\n"+known).substr(0,24));save(path,known);
    api.call("config/update","{\"name\":"+ServiceJson::quote(remote)+",\"parameters\":{\"known_hosts_file\":"+ServiceJson::quote(path.string())+"},\"opt\":{\"nonInteractive\":true}}");
   }
  }
  if(fingerprint(read(config))!=hash)throw Error("configuration","Cloud settings changed. Please connect the account again.");
  save(config,read(candidate));remember(config,remote,friendly,1);out.append_attribute("name")=friendly.c_str();return;
 }
 RcloneApi api(config);
 if(operation=="cloud-accounts"){
  for(const auto& p:providers){auto item=out.append_child("provider");item.append_attribute("id")=p.id;item.append_attribute("name")=p.label;item.append_attribute("browser")=p.oauth;}
  for(const auto& a:accounts(api,config)){auto item=out.append_child("account");item.append_attribute("id")=a.key.c_str();item.append_attribute("name")=a.name.c_str();item.append_attribute("provider")=a.type.c_str();item.append_attribute("connected")=a.connected;}
  return;
 }
 auto a=account(api,config,arg(args,"--key"));
 if(operation=="cloud-rename"){
  const auto name=arg(args,"--value");if(!label(name))throw Error("configuration","Enter a name of up to 80 characters.");remember(config,a.remote,name,-1);
 }else if(operation=="cloud-disconnect"){
  if(arg(args,"--overwrite")!="true")throw Error("confirmation","Confirm before removing an account.");api.call("config/delete","{\"name\":"+ServiceJson::quote(a.remote)+"}");
 }else if(operation=="cloud-test"){
  auto job=api.call("operations/stat","{\"fs\":"+ServiceJson::quote(a.remote+":")+",\"remote\":\"\",\"_async\":true}");
  try{api.waitJob(job.number("jobid"));remember(config,a.remote,a.name,1);}catch(...){remember(config,a.remote,a.name,0);throw;}out.append_attribute("name")=a.name.c_str();
 }else throw Error("configuration","Unknown cloud account action.");
}
}
