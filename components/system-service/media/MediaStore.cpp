#include "MediaStore.h"
#include "../SafeText.h"
#include <curl/curl.h>
#include <openssl/sha.h>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <algorithm>
#include <cctype>
#include <stdexcept>
#include <fcntl.h>
#include <chrono>
#include <sys/statvfs.h>
#include <sys/stat.h>
#include <unistd.h>
namespace media {namespace {
namespace fs=std::filesystem;
constexpr std::size_t limit=16*1024*1024;
[[noreturn]] void fail(const char* s){throw std::runtime_error(s);}
std::string arg(const std::map<std::string,std::string>& a,const char* k){auto i=a.find(k);return i==a.end()?"":i->second;}
std::string read(const fs::path& p,std::size_t max=limit){int fd=open(p.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC|O_NONBLOCK);if(fd<0)fail("Cannot read playlist file");struct stat st{};if(fstat(fd,&st) || !S_ISREG(st.st_mode) || st.st_size<0 || std::uint64_t(st.st_size)>max){close(fd);fail("Invalid or oversized playlist file");}std::string s;char b[8192];ssize_t n;while((n=::read(fd,b,sizeof(b)))>0){if(s.size()+n>max){close(fd);fail("Playlist is too large");}s.append(b,n);}close(fd);if(n<0)fail("Cannot read playlist file");return s;}
void directory(const fs::path& p){fs::path current=p.root_path();if(!p.is_absolute())fail("Media storage unavailable");for(const auto& part:p.relative_path()){if(part==".." || part==".")fail("Invalid media directory");current/=part;struct stat st{};if(lstat(current.c_str(),&st)){if(errno!=ENOENT || mkdir(current.c_str(),0700))fail("Cannot create media directory");}else if(!S_ISDIR(st.st_mode))fail("Unsafe media directory");}}
void write(const fs::path& p,const std::string& text){directory(p.parent_path());auto temp=p.string()+".new-"+std::to_string(getpid());int fd=open(temp.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(fd<0)fail("Cannot save playlist");std::size_t done=0;bool ok=true;while(done<text.size()){auto n=::write(fd,text.data()+done,text.size()-done);if(n<0 && errno==EINTR)continue;if(n<=0){ok=false;break;}done+=n;}if(fsync(fd))ok=false;close(fd);if(!ok || rename(temp.c_str(),p.c_str())){unlink(temp.c_str());fail("Cannot save playlist");}}
std::string id(const std::string& s){unsigned char digest[SHA256_DIGEST_LENGTH];SHA256(reinterpret_cast<const unsigned char*>(s.data()),s.size(),digest);const char* hex="0123456789abcdef";std::string result;for(int i=0;i<16;++i){result+=hex[digest[i]>>4];result+=hex[digest[i]&15];}return result;}
bool remote(const std::string& s){return s.rfind("https://",0)==0 || s.rfind("http://",0)==0;}
void validate(const std::string& source){if(source.empty() || source.size()>4096 || source.find('\0')!=std::string::npos || std::any_of(source.begin(),source.end(),[](unsigned char c){return c<32 || c==127;}))fail("Invalid playlist source");if(!remote(source) && !fs::path(source).is_absolute())fail("Use an HTTP/HTTPS URL or an absolute local path");}
constexpr std::uint64_t sourceLimit=128ULL*1024*1024;
struct SourceFile{fs::path path;~SourceFile(){if(!path.empty())unlink(path.c_str());}};
struct Transfer{int fd;std::uint64_t bytes=0,maximum=0;CURL* curl=nullptr;bool failed=false;std::chrono::steady_clock::time_point last{};};
std::size_t receive(char* data,std::size_t size,std::size_t count,void* raw){
 auto& t=*static_cast<Transfer*>(raw);if(count && size>sourceLimit/count)return 0;const auto bytes=size*count;if(bytes>t.maximum-t.bytes){t.failed=true;return 0;}
 std::size_t done=0;while(done<bytes){auto n=::write(t.fd,data+done,bytes-done);if(n<0 && errno==EINTR)continue;if(n<=0){t.failed=true;return 0;}done+=n;}t.bytes+=bytes;
 const auto now=std::chrono::steady_clock::now();if(now-t.last>=std::chrono::milliseconds(200)){curl_off_t total=0;curl_easy_getinfo(t.curl,CURLINFO_CONTENT_LENGTH_DOWNLOAD_T,&total);std::printf("RETRORUN_PROGRESS %llu %llu\n",static_cast<unsigned long long>(t.bytes),static_cast<unsigned long long>(total>0?total:0));std::fflush(stdout);t.last=now;}return bytes;
}
void fetch(const std::string& url,const fs::path& path){
 int fd=open(path.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(fd<0)fail("Cannot create playlist download");
 struct Close{int fd;~Close(){close(fd);}} closeFile{fd};struct statvfs disk{};if(fstatvfs(fd,&disk))fail("Cannot check playlist storage");
 const auto available=std::uint64_t(disk.f_bavail)*disk.f_frsize;if(available<8*1024*1024)fail("Not enough free space for playlist");
 CURL* c=curl_easy_init();if(!c)fail("Network unavailable");struct Curl{CURL* c;~Curl(){curl_easy_cleanup(c);}} cleanup{c};Transfer transfer{fd,0,std::min(sourceLimit,available-8*1024*1024),c};
 curl_easy_setopt(c,CURLOPT_URL,url.c_str());curl_easy_setopt(c,CURLOPT_PROTOCOLS,CURLPROTO_HTTP|CURLPROTO_HTTPS);curl_easy_setopt(c,CURLOPT_REDIR_PROTOCOLS,CURLPROTO_HTTP|CURLPROTO_HTTPS);curl_easy_setopt(c,CURLOPT_FOLLOWLOCATION,1L);curl_easy_setopt(c,CURLOPT_MAXREDIRS,5L);curl_easy_setopt(c,CURLOPT_CONNECTTIMEOUT,10L);curl_easy_setopt(c,CURLOPT_TIMEOUT,300L);curl_easy_setopt(c,CURLOPT_LOW_SPEED_LIMIT,100L);curl_easy_setopt(c,CURLOPT_LOW_SPEED_TIME,30L);curl_easy_setopt(c,CURLOPT_NOSIGNAL,1L);curl_easy_setopt(c,CURLOPT_MAXFILESIZE_LARGE,static_cast<curl_off_t>(transfer.maximum));curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,receive);curl_easy_setopt(c,CURLOPT_WRITEDATA,&transfer);curl_easy_setopt(c,CURLOPT_USERAGENT,"RetroRun-Media/1.0");const auto status=curl_easy_perform(c);long http=0;curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&http);
 if(status==CURLE_FILESIZE_EXCEEDED || transfer.failed)fail("Playlist exceeds the 128 MiB limit or available storage");
 if(status==CURLE_OPERATION_TIMEDOUT)fail("Playlist download timed out");
 if(status!=CURLE_OK || http<200 || http>=300)fail("Unable to download playlist. Check the connection and source.");
 if(fsync(fd))fail("Cannot save playlist download");
 std::printf("RETRORUN_PROGRESS %llu %llu\n",static_cast<unsigned long long>(transfer.bytes),static_cast<unsigned long long>(transfer.bytes));std::fflush(stdout);
}
Playlist load(const std::string& source,const fs::path& config){
 SourceFile temporary;fs::path path=source;if(remote(source)){temporary.path=config/(".source-"+std::to_string(getpid())+".part");unlink(temporary.path.c_str());fetch(source,temporary.path);path=temporary.path;}
 struct stat info{};if(lstat(path.c_str(),&info) || !S_ISREG(info.st_mode) || info.st_size<0 || std::uint64_t(info.st_size)>sourceLimit)fail("Invalid or oversized playlist file");
 std::ifstream input(path,std::ios::binary);if(!input)fail("Cannot read playlist file");return parseM3UStream(input);
}
std::string resolve(const std::string& entry,const std::string& source){if(remote(entry))return entry;if(entry.find("://")!=std::string::npos || entry.rfind("-",0)==0)return {};if(remote(source)){CURLU* u=curl_url();if(!u)return {};std::string value;if(curl_url_set(u,CURLUPART_URL,source.c_str(),0)==CURLUE_OK && curl_url_set(u,CURLUPART_URL,entry.c_str(),0)==CURLUE_OK){char* text=nullptr;if(curl_url_get(u,CURLUPART_URL,&text,0)==CURLUE_OK){value=text;curl_free(text);}}curl_url_cleanup(u);return value;}fs::path p=entry;return (p.is_absolute()?p:fs::path(source).parent_path()/p).lexically_normal().string();}
void number(std::string& out,std::uint32_t n){for(int i=0;i<4;++i)out.push_back(char(n>>(i*8)));}
void field(std::string& out,const std::string& s){number(out,s.size());out+=s;}
std::string catalog(Playlist p,const std::string& source,const std::string& name){if(p.hlsManifest){p={};p.groups.push_back({"",{0}});p.entries.push_back({name,source,0,MediaType::Unknown});}std::string data="RRMEDIA1";number(data,p.groups.size());number(data,p.entries.size());for(const auto& g:p.groups)field(data,g.name);for(const auto& e:p.entries){field(data,e.name.empty()?"Media "+std::to_string(&e-p.entries.data()+1):e.name);field(data,resolve(e.url,source));number(data,e.group);}if(data.size()>96*1024*1024)fail("Prepared playlist exceeds the 96 MiB limit");return data;}
}

void handle(pugi::xml_node result,const std::map<std::string,std::string>& args){
 const fs::path config=fs::path(arg(args,"--preferences")).parent_path()/"media";directory(config);
 const auto operation=arg(args,"--operation");const fs::path imports=fs::path(arg(args,"--root"))/"media";directory(imports);result.append_attribute("directory")=imports.c_str();
 pugi::xml_document settings;const auto settingsPath=config/"playlists.xml";struct stat st{};if(!lstat(settingsPath.c_str(),&st)){const auto text=read(settingsPath,2*1024*1024);if(!settings.load_buffer(text.data(),text.size()))fail("Invalid media configuration");}auto root=settings.child("playlists");if(!root)root=settings.append_child("playlists");
 auto save=[&]{std::ostringstream out;settings.save(out,"",pugi::format_raw);write(settingsPath,out.str());};
 if(operation=="media-list"){
  unsigned count=0;for(auto item:root.children("playlist")){if(++count>256)break;auto row=result.append_child("playlist");row.append_attribute("id")=item.attribute("id").value();row.append_attribute("name")=item.attribute("name").value();}
  unsigned seen=0;for(const auto& entry:fs::directory_iterator(imports)){if(++seen>512)break;auto ext=entry.path().extension().string();std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return std::tolower(c);});const auto filename=entry.path().filename().string();if(!service_text::validUtf8(filename) || std::any_of(filename.begin(),filename.end(),[](unsigned char c){return c<32 || c==127;}))continue;if(entry.is_symlink() || !entry.is_regular_file() || (ext!=".url" && ext!=".m3u" && ext!=".m3u8"))continue;auto row=result.append_child("import");row.append_attribute("name")=entry.path().filename().c_str();}return;
 }
 const auto selected=arg(args,"--identifier");pugi::xml_node item;
 for(auto node:root.children("playlist"))if(selected==node.attribute("id").value()){item=node;break;}
 if(operation=="media-add" || operation=="media-import"){
  std::string source,name;
  if(operation=="media-import"){const auto filename=arg(args,"--filename");if(filename.empty() || filename=="." || filename==".." || filename.find('/')!=std::string::npos || filename.find('\\')!=std::string::npos)fail("Invalid import filename");const auto path=imports/filename;name=path.stem().string();auto ext=path.extension().string();std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return std::tolower(c);});if(ext==".url"){std::istringstream input(read(path,8192));std::string line;while(std::getline(input,line)){if(!line.empty() && line.back()=='\r')line.pop_back();if(line.rfind("URL=",0)==0){source=line.substr(4);break;}if(remote(line)){source=line;break;}}}else source=path.string();
  }else{char entered[4098]{};std::cin.getline(entered,sizeof(entered));if(std::cin.fail() && !std::cin.eof())fail("Playlist URL is too long");source=entered;name="Playlist "+std::to_string(std::distance(root.children("playlist").begin(),root.children("playlist").end())+1);}
  validate(source);const auto key=id(source);for(auto node:root.children("playlist"))if(key==node.attribute("id").value())item=node;
  auto parsed=load(source,config);if(parsed.entries.empty() && !parsed.hlsManifest)fail("No media entries found in playlist");write(config/(key+".catalog"),catalog(std::move(parsed),source,name));
  if(!item){if(std::distance(root.children("playlist").begin(),root.children("playlist").end())>=256)fail("Too many playlists");item=root.append_child("playlist");item.append_attribute("id")=key.c_str();item.append_attribute("name")=name.c_str();item.append_attribute("source")=source.c_str();}save();return;
 }
 if(!item)fail("Playlist unavailable");const auto key=std::string(item.attribute("id").value());if(key.size()!=32 || key.find_first_not_of("0123456789abcdef")!=std::string::npos)fail("Invalid playlist identifier");
 if(operation=="media-remove"){root.remove_child(item);save();unlink((config/(key+".catalog")).c_str());return;}
 const auto path=config/(key+".catalog");
 if(operation=="media-refresh"){const std::string source=item.attribute("source").value();validate(source);auto parsed=load(source,config);if(parsed.entries.empty() && !parsed.hlsManifest)fail("No media entries found in playlist");write(path,catalog(std::move(parsed),source,item.attribute("name").value()));return;}
 if(operation!="media-open")fail("Unsupported media operation");const auto data=readCatalog(path);result.append_attribute("catalog")=path.c_str();result.append_attribute("entries")=static_cast<unsigned>(data.entries.size());
}
}
