#include "MediaStore.h"
#include "../../../src/platform/StorageMountGuard.h"
#include "EpgBackend.h"
#include "EpgSources.h"
#include <ctime>
#ifdef __linux__
#include <sys/resource.h>
#endif
#include "../SafeText.h"
#include "../StorageWriteLock.h"
#include <curl/curl.h>
#include <openssl/sha.h>
#include <fstream>
#include <iostream>
#include <iterator>
#include <sstream>
#include <algorithm>
#include <cctype>
#include <cstring>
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
constexpr const char* sourceMarker="RetroRun playlist staging v1\n";
struct SourceFile{fs::path path,folder;~SourceFile(){if(!path.empty())unlink(path.c_str());if(!folder.empty()){unlink((folder/".owner").c_str());rmdir(folder.c_str());}}};
void cleanSources(const fs::path& cache){
 // Called with the common OS writer lock; only our marked flat work folders
 // can be reclaimed after a killed/cancelled download. Never follow links.
 for(const auto& entry:fs::directory_iterator(cache)){
  if(entry.path().filename().string().rfind(".source-",0) || !fs::is_directory(entry.symlink_status()))continue;
  const auto folder=entry.path();struct stat st{};const auto owner=folder/".owner";
  if(lstat(owner.c_str(),&st) || !S_ISREG(st.st_mode) || st.st_size!=static_cast<off_t>(std::strlen(sourceMarker)))continue;
  try{if(read(owner,64)!=sourceMarker)continue;}catch(...){continue;}
  unlink((folder/"playlist.part").c_str());unlink(owner.c_str());rmdir(folder.c_str());
 }
}
struct Transfer{int fd;std::uint64_t bytes=0,maximum=0;CURL* curl=nullptr;bool exceeded=false;int writeError=0;std::chrono::steady_clock::time_point last{};};
std::size_t receive(char* data,std::size_t size,std::size_t count,void* raw){
 auto& t=*static_cast<Transfer*>(raw);if(count && size>sourceLimit/count)return 0;const auto bytes=size*count;if(bytes>t.maximum-t.bytes){t.exceeded=true;return 0;}
 std::size_t done=0;while(done<bytes){auto n=::write(t.fd,data+done,bytes-done);if(n<0 && errno==EINTR)continue;if(n<=0){t.writeError=errno;return 0;}done+=n;}t.bytes+=bytes;
 const auto now=std::chrono::steady_clock::now();if(now-t.last>=std::chrono::milliseconds(200)){curl_off_t total=0;curl_easy_getinfo(t.curl,CURLINFO_CONTENT_LENGTH_DOWNLOAD_T,&total);std::printf("RETRORUN_PROGRESS %llu %llu\n",static_cast<unsigned long long>(t.bytes),static_cast<unsigned long long>(total>0?total:0));std::fflush(stdout);t.last=now;}return bytes;
}
void fetch(const std::string& url,const fs::path& path,long timeout=300){
 int fd=open(path.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600);if(fd<0)fail("Cannot create playlist download");
 struct Close{int fd;~Close(){close(fd);}} closeFile{fd};struct statvfs disk{};if(fstatvfs(fd,&disk))fail("Cannot check playlist storage");
 const auto available=std::uint64_t(disk.f_bavail)*disk.f_frsize;if(available<8*1024*1024)fail("Not enough free space for playlist");
 CURL* c=curl_easy_init();if(!c)fail("Network unavailable");struct Curl{CURL* c;~Curl(){curl_easy_cleanup(c);}} cleanup{c};Transfer transfer{fd,0,std::min(sourceLimit,available-8*1024*1024),c};
 curl_easy_setopt(c,CURLOPT_URL,url.c_str());curl_easy_setopt(c,CURLOPT_PROTOCOLS,CURLPROTO_HTTP|CURLPROTO_HTTPS);curl_easy_setopt(c,CURLOPT_REDIR_PROTOCOLS,url.rfind("https://",0)==0?CURLPROTO_HTTPS:CURLPROTO_HTTP|CURLPROTO_HTTPS);curl_easy_setopt(c,CURLOPT_FOLLOWLOCATION,1L);curl_easy_setopt(c,CURLOPT_MAXREDIRS,5L);curl_easy_setopt(c,CURLOPT_CONNECTTIMEOUT,10L);curl_easy_setopt(c,CURLOPT_TIMEOUT,timeout);curl_easy_setopt(c,CURLOPT_LOW_SPEED_LIMIT,100L);curl_easy_setopt(c,CURLOPT_LOW_SPEED_TIME,30L);curl_easy_setopt(c,CURLOPT_NOSIGNAL,1L);curl_easy_setopt(c,CURLOPT_MAXFILESIZE_LARGE,static_cast<curl_off_t>(transfer.maximum));curl_easy_setopt(c,CURLOPT_WRITEFUNCTION,receive);curl_easy_setopt(c,CURLOPT_WRITEDATA,&transfer);curl_easy_setopt(c,CURLOPT_USERAGENT,"RetroRun-Media/1.0");const auto status=curl_easy_perform(c);long http=0;curl_easy_getinfo(c,CURLINFO_RESPONSE_CODE,&http);
 if(status==CURLE_FILESIZE_EXCEEDED || transfer.exceeded){if(transfer.maximum<sourceLimit)fail("Not enough free space on game storage for playlist download");fail("Playlist exceeds the 128 MiB download limit");}
 if(transfer.writeError==ENOSPC)fail("Not enough free space on game storage for playlist download");
 if(transfer.writeError)fail("Cannot write playlist download to game storage");
 if(status==CURLE_OPERATION_TIMEDOUT)fail("Playlist download timed out");
 if(status!=CURLE_OK || http<200 || http>=300)fail("Unable to download playlist. Check the connection and source.");
 if(fsync(fd))fail("Cannot save playlist download");
 std::printf("RETRORUN_PROGRESS %llu %llu\n",static_cast<unsigned long long>(transfer.bytes),static_cast<unsigned long long>(transfer.bytes));std::fflush(stdout);
}
Playlist load(const std::string& source,const fs::path& config){
 SourceFile temporary;fs::path path=source;if(remote(source)){
  cleanSources(config);std::string pattern=(config/".source-XXXXXX").string();
  if(!mkdtemp(pattern.data()))fail("Cannot create playlist work folder on game storage");temporary.folder=pattern;
  write(temporary.folder/".owner",sourceMarker);temporary.path=temporary.folder/"playlist.part";
  fetch(source,temporary.path);path=temporary.path;
 }
 struct stat info{};if(lstat(path.c_str(),&info) || !S_ISREG(info.st_mode) || info.st_size<0 || std::uint64_t(info.st_size)>sourceLimit)fail("Invalid or oversized playlist file");
 std::ifstream input(path,std::ios::binary);if(!input)fail("Cannot read playlist file");return parseM3UStream(input);
}
std::string resolve(const std::string& entry,const std::string& source){if(remote(entry))return entry;if(entry.find("://")!=std::string::npos || entry.rfind("-",0)==0)return {};if(remote(source)){CURLU* u=curl_url();if(!u)return {};std::string value;if(curl_url_set(u,CURLUPART_URL,source.c_str(),0)==CURLUE_OK && curl_url_set(u,CURLUPART_URL,entry.c_str(),0)==CURLUE_OK){char* text=nullptr;if(curl_url_get(u,CURLUPART_URL,&text,0)==CURLUE_OK){value=text;curl_free(text);}}curl_url_cleanup(u);return value;}fs::path p=entry;return (p.is_absolute()?p:fs::path(source).parent_path()/p).lexically_normal().string();}
void number(std::string& out,std::uint32_t n){for(int i=0;i<4;++i)out.push_back(char(n>>(i*8)));}
void field(std::string& out,const std::string& s){number(out,s.size());out+=s;}
std::string catalog(Playlist p,const std::string& source,const std::string& name){if(p.hlsManifest){p={};p.groups.push_back({"",{0}});p.entries.push_back({name,source,0,MediaType::Unknown});}std::string data="RRMEDIA2";number(data,p.groups.size());number(data,p.entries.size());for(const auto& g:p.groups)field(data,g.name);for(const auto& e:p.entries){field(data,e.name.empty()?"Media "+std::to_string(&e-p.entries.data()+1):e.name);field(data,resolve(e.url,source));number(data,e.group);field(data,e.tvgId);field(data,e.tvgName);field(data,e.tvgLogo);}if(data.size()>96*1024*1024)fail("Prepared playlist exceeds the 96 MiB limit");return data;}
}

namespace {
bool prepareCachedEpg(const fs::path& cache,const fs::path& catalog){
 struct stat previous{};if(lstat(cache.c_str(),&previous) || !S_ISREG(previous.st_mode))return false;
 // Existing caches are upgraded once by the service, without a network request.
 std::ifstream input(cache,std::ios::binary);char header[256]{};input.read(header,sizeof(header));
 if(std::string(header,static_cast<std::size_t>(input.gcount())).find("<epg version=\"2\"")!=std::string::npos)return true;
 try{auto data=readEpg(cache);bindEpg(data,readCatalog(catalog));writeEpg(cache,data);
  const timespec times[2]={{previous.st_atime,0},{previous.st_mtime,0}};utimensat(AT_FDCWD,cache.c_str(),times,0);return true;
 }catch(...){std::cerr<<"IPTV EPG: cached bindings unavailable; previous guide retained\n";return false;}
}
void storeEpgUrls(pugi::xml_node item,const std::vector<std::string>& urls){
 std::vector<std::string> previous;for(auto n:item.children("epgUrl"))previous.emplace_back(n.text().get());
 if(previous==urls)return;
 // Retain the selected declaration by URL across playlist reordering.
 std::string selected;const auto index=item.attribute("epgPlaylistIndex").as_uint();if(index<previous.size())selected=previous[index];
 while(item.remove_child("epgUrl")){}for(const auto& url:urls)item.append_child("epgUrl").text()=url.c_str();
 auto a=item.attribute("epgPlaylistIndex");if(!a)a=item.append_attribute("epgPlaylistIndex");a=0;
 for(std::size_t i=0;i<urls.size();++i)if(urls[i]==selected)a=static_cast<unsigned>(i);
 if(!item.attribute("epgEnabled") && !urls.empty())item.append_attribute("epgEnabled")=true;
 if(!*item.attribute("epgSource").value() && !*item.attribute("epgPreset").value()){
  auto required=item.attribute("epgRefreshRequired");if(!required)required=item.append_attribute("epgRefreshRequired");required=true;
 }
}
std::string selectedEpgSource(pugi::xml_node item,std::string& choice,std::string& label){
 if(*item.attribute("epgSource").value()){choice="custom";label="Custom URL / local XMLTV";return item.attribute("epgSource").value();}
 if(const auto* country=epgCountry(item.attribute("epgCountry").value())){const std::string provider=item.attribute("epgProvider").as_string("auto");const auto urls=epgProviderUrls(country->code,provider);choice=provider;label=provider=="auto"?"Auto":provider;for(const auto& p:epgProviders)if(provider==p.id)label=p.name;return urls.empty()?std::string{}:urls.front();}
 if(const auto* preset=epgSourcePreset(item.attribute("epgPreset").value())){choice=preset->id;label=preset->label;return preset->url;}
 unsigned i=0;for(auto node:item.children("epgUrl")){if(i++==item.attribute("epgPlaylistIndex").as_uint()){choice="playlist:"+std::to_string(i-1);label="Playlist guide "+std::to_string(i);return node.text().get();}}
 choice.clear();label="Not configured";return {};
}
}

void handle(pugi::xml_node result,const std::map<std::string,std::string>& args){
 const fs::path preferences=fs::path(arg(args,"--preferences")).parent_path()/"media";
 const fs::path storage=arg(args,"--root");requireGameStorageMount(storage);
 struct statvfs mountInfo{};const bool readOnly=arg(args,"--read-only")=="true"||(!statvfs(storage.c_str(),&mountInfo)&&(mountInfo.f_flag&ST_RDONLY));
 const bool perCard=arg(args,"--per-card")=="true";
 const fs::path stored=storage/"media/.retrorun";
 const fs::path config=perCard?(readOnly?preferences/"cards"/id(storage.string()):stored):preferences;directory(config);
 const auto operation=arg(args,"--operation");
 struct WriteLock{int fd=-1;~WriteLock(){if(fd>=0)close(fd);}} lock;
 if(operation!="media-open" && operation!="media-list")lock.fd=storageWriteLock();
 const fs::path imports=fs::path(arg(args,"--root"))/"media";
 std::error_code importsError;const bool haveImports=fs::is_directory(imports,importsError);
 if(operation!="media-list"||haveImports)directory(imports);
 result.append_attribute("directory")=imports.c_str();
 const auto cacheRoot=arg(args,"--cache-root");
 const auto cacheIdentity=perCard&&arg(args,"--legacy-catalog")!="true"?preferences.string()+"\n"+storage.string():preferences.string();
 const fs::path cache=(cacheRoot.empty()?imports:fs::path(cacheRoot)/"media")/".retrorun-cache"/id(cacheIdentity);directory(cache);
 pugi::xml_document settings;const auto settingsPath=config/"playlists.xml";auto readPath=settingsPath;struct stat st{};
 if(lstat(readPath.c_str(),&st)&&errno==ENOENT&&perCard){
  if(readOnly&&!lstat((stored/"playlists.xml").c_str(),&st))readPath=stored/"playlists.xml";
  else if(arg(args,"--legacy-catalog")=="true")readPath=preferences/"playlists.xml";
 }
 if(!lstat(readPath.c_str(),&st)){const auto text=read(readPath,2*1024*1024);if(!settings.load_buffer(text.data(),text.size()))fail("Invalid media configuration");}
 auto root=settings.child("playlists");if(!root)root=settings.append_child("playlists");
 auto save=[&]{std::ostringstream out;settings.save(out,"",pugi::format_raw);write(settingsPath,out.str());};
 if(operation=="media-list"){
  unsigned count=0;for(auto item:root.children("playlist")){if(++count>256)break;auto row=result.append_child("playlist");row.append_attribute("id")=item.attribute("id").value();row.append_attribute("name")=item.attribute("name").value();row.append_attribute("source")=item.attribute("source").value();row.append_attribute("storage")=item.attribute("storage").value();row.append_attribute("import-file")=item.attribute("import-file").value();}
  if(!haveImports)return;
  unsigned seen=0;for(const auto& entry:fs::directory_iterator(imports)){if(++seen>512)break;auto ext=entry.path().extension().string();std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return std::tolower(c);});const auto filename=entry.path().filename().string();if(!service_text::validUtf8(filename) || std::any_of(filename.begin(),filename.end(),[](unsigned char c){return c<32 || c==127;}))continue;if(entry.is_symlink() || !entry.is_regular_file() || (ext!=".url" && ext!=".m3u" && ext!=".m3u8"))continue;auto row=result.append_child("import");row.append_attribute("name")=entry.path().filename().c_str();}return;
 }
 const auto selected=arg(args,"--identifier");pugi::xml_node item;
 for(auto node:root.children("playlist"))if(selected==node.attribute("id").value()){item=node;break;}
 if(operation=="media-add" || operation=="media-import"){
  std::string source,name;
  if(operation=="media-import"){const auto filename=arg(args,"--filename");if(filename.empty() || filename=="." || filename==".." || filename.find('/')!=std::string::npos || filename.find('\\')!=std::string::npos)fail("Invalid import filename");const auto path=imports/filename;name=path.stem().string();auto ext=path.extension().string();std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return std::tolower(c);});if(ext==".url"){std::istringstream input(read(path,8192));std::string line;while(std::getline(input,line)){if(!line.empty() && line.back()=='\r')line.pop_back();if(line.rfind("URL=",0)==0){source=line.substr(4);break;}if(remote(line)){source=line;break;}}}else source=path.string();
  }else{char entered[4098]{};std::cin.getline(entered,sizeof(entered));if(std::cin.fail() && !std::cin.eof())fail("Playlist URL is too long");source=entered;name="Playlist "+std::to_string(std::distance(root.children("playlist").begin(),root.children("playlist").end())+1);}
  validate(source);const auto key=id(source);for(auto node:root.children("playlist"))if(key==node.attribute("id").value())item=node;
  auto parsed=load(source,cache);if(parsed.entries.empty() && !parsed.hlsManifest)fail("No media entries found in playlist");const auto declaredEpg=parsed.epgUrls;result.append_attribute("warnings")=static_cast<unsigned>(parsed.warnings);write(cache/(key+".catalog"),catalog(std::move(parsed),source,name));unlink((config/(key+".catalog")).c_str());
  if(!item){if(std::distance(root.children("playlist").begin(),root.children("playlist").end())>=256)fail("Too many playlists");item=root.append_child("playlist");item.append_attribute("id")=key.c_str();item.append_attribute("name")=name.c_str();item.append_attribute("source")=source.c_str();}
  if(operation=="media-import"){
   auto storage=item.attribute("storage");if(!storage)storage=item.append_attribute("storage");storage=arg(args,"--root").c_str();
   auto imported=item.attribute("import-file");if(!imported)imported=item.append_attribute("import-file");imported=arg(args,"--filename").c_str();
  }
  result.append_attribute("id")=key.c_str();storeEpgUrls(item,declaredEpg);save();return;
 }
 if(!item)fail("Playlist unavailable");const auto key=std::string(item.attribute("id").value());if(key.size()!=32 || key.find_first_not_of("0123456789abcdef")!=std::string::npos)fail("Invalid playlist identifier");
 if(operation=="media-rename"){
  auto name=arg(args,"--value");const auto first=name.find_first_not_of(" ");if(first==std::string::npos)fail("Enter a playlist name");name.erase(0,first);name.erase(name.find_last_not_of(" ")+1);
  if(name.size()>160 || !service_text::validUtf8(name) || std::any_of(name.begin(),name.end(),[](unsigned char c){return c<32 || c==127;}))fail("Invalid playlist name");
  item.attribute("name")=name.c_str();save();return;
 }
 if(operation=="media-remove"){root.remove_child(item);save();unlink((config/(key+".catalog")).c_str());unlink((cache/(key+".catalog")).c_str());unlink((cache/(key+".epg.xml")).c_str());return;}
 const auto path=cache/(key+".catalog");const auto legacyPath=config/(key+".catalog");
 if(operation.rfind("media-epg-",0)==0){
  auto epgPath=cache/(key+".epg.xml");
  auto selectCache=[&]{epgPath=cache/(key+".epg.xml");if(epgCountry(item.attribute("epgCountry").value()) && !*item.attribute("epgSource").value())epgPath=cache/(key+"-"+item.attribute("epgCountry").value()+"-"+id(item.attribute("epgProvider").as_string("auto"))+".epg.xml");};selectCache();auto set=[&](const char* key,const std::string& value){auto a=item.attribute(key);if(!a)a=item.append_attribute(key);a=value.c_str();};
  if(operation=="media-epg-enable"){const auto value=arg(args,"--value");if(value!="true" && value!="false")fail("Invalid EPG setting");set("epgEnabled",value);save();}
  else if(operation=="media-epg-country"){
   const auto country=arg(args,"--value");if(!epgCountry(country))fail("Invalid EPG country");set("epgCountry",country);set("epgProvider","auto");set("epgSource","");set("epgEnabled","true");set("epgRefreshRequired","false");selectCache();save();
  }else if(operation=="media-epg-source"){
   char entered[4098]{};std::cin.getline(entered,sizeof(entered));if(std::cin.fail() && !std::cin.eof())fail("Invalid EPG source");const std::string source=entered;validate(source);
   set("epgSource",source);set("epgEnabled","true");set("epgRefreshRequired","true");save();
  }else if(operation=="media-epg-choice"){
   const auto choice=arg(args,"--value");
   if(choice=="auto" || choice=="iptv-epg" || choice=="epgshare" || choice=="freeepg"){
    if(epgProviderUrls(item.attribute("epgCountry").value(),choice).empty())fail("Select a supported EPG country first");set("epgProvider",choice);
   }else if(epgSourcePreset(choice)){set("epgPreset",choice);set("epgCountry","");}
   else if(choice.rfind("playlist:",0)==0){
    const auto text=choice.substr(9);if(text.empty() || text.size()>2 || text.find_first_not_of("0123456789")!=std::string::npos)fail("Invalid EPG choice");
    const auto index=std::stoul(text);if(index>=static_cast<unsigned>(std::distance(item.children("epgUrl").begin(),item.children("epgUrl").end())))fail("Playlist has no EPG source");
    set("epgPlaylistIndex",text);set("epgPreset","");set("epgCountry","");
   }else fail("Invalid EPG choice");
   // An explicit source selection replaces the previous custom override.
   set("epgSource","");set("epgEnabled","true");set("epgRefreshRequired","true");save();
  }else if(operation=="media-epg-refresh"){
   #ifdef __linux__
   struct rlimit limit{};if(!getrlimit(RLIMIT_AS,&limit)){limit.rlim_cur=std::min<rlim_t>(limit.rlim_cur,384ULL*1024*1024);setrlimit(RLIMIT_AS,&limit);}
#endif
   if(!item.attribute("epgEnabled").as_bool())fail("EPG is disabled");std::string choice,label;const auto source=selectedEpgSource(item,choice,label);if(source.empty())fail("Configure an EPG source first");validate(source);
   auto playlist=readCatalog(fs::exists(path)?path:legacyPath);playlist.epgCountry=item.attribute("epgCountry").value();
   auto sources=choice=="auto"?epgProviderUrls(playlist.epgCountry,"auto"):std::vector<std::string>{source};
   const auto data=loadEpgWithFallback(sources,[&](const std::string& candidate){
    validate(candidate);SourceFile temporary;fs::path input=candidate;
    if(remote(candidate)){cleanSources(cache);std::string pattern=(cache/".source-XXXXXX").string();if(!mkdtemp(pattern.data()))fail("Cannot create EPG work folder");temporary.folder=pattern;write(temporary.folder/".owner",sourceMarker);temporary.path=temporary.folder/"playlist.part";fetch(candidate,temporary.path,60);input=temporary.path;}
    struct stat st{};if(lstat(input.c_str(),&st) || !S_ISREG(st.st_mode) || st.st_size<0 || std::uint64_t(st.st_size)>sourceLimit)fail("Invalid or oversized EPG source");
    return parseXmltv(input,playlist,std::time(nullptr));
   });writeEpg(epgPath,data);set("epgRefreshRequired","false");save();
  }else if(operation!="media-epg-status")fail("Unsupported EPG operation");
  selectCache();
  result.append_attribute("refreshRequired")=item.attribute("epgRefreshRequired").as_bool();result.append_attribute("enabled")=item.attribute("epgEnabled").as_bool();std::string choice,label;const auto effective=selectedEpgSource(item,choice,label);result.append_attribute("configured")=!effective.empty();
  result.append_attribute("choice")=choice.c_str();result.append_attribute("sourceLabel")=label.c_str();
  result.append_attribute("country")=item.attribute("epgCountry").value();
  for(const auto& country:epgCountries){auto row=result.append_child("epgCountry");row.append_attribute("id")=country.code;row.append_attribute("label")=country.name;}
  if(epgCountry(item.attribute("epgCountry").value())){auto row=result.append_child("epgChoice");row.append_attribute("id")="auto";row.append_attribute("label")="Auto";for(const auto& provider:epgProviders)if(!epgProviderUrls(item.attribute("epgCountry").value(),provider.id).empty()){auto option=result.append_child("epgChoice");option.append_attribute("id")=provider.id;option.append_attribute("label")=provider.name;}}
  unsigned index=0;for(auto n:item.children("epgUrl")){auto row=result.append_child("epgChoice");row.append_attribute("id")=("playlist:"+std::to_string(index)).c_str();row.append_attribute("label")=("Playlist guide "+std::to_string(++index)).c_str();}
  for(const auto& preset:epgSourcePresets){auto row=result.append_child("epgChoice");row.append_attribute("id")=preset.id;row.append_attribute("label")=preset.label;}
  struct stat st{};if(prepareCachedEpg(epgPath,fs::exists(path)?path:legacyPath) && !lstat(epgPath.c_str(),&st)){try{const auto cached=readEpg(epgPath);result.append_attribute("cache")=epgPath.c_str();result.append_attribute("updated")=static_cast<long long>(cached.updated);}catch(...){result.attribute("refreshRequired")=true;}}
  return;
 }
 if(operation=="media-refresh"){const std::string source=item.attribute("source").value();validate(source);auto parsed=load(source,cache);if(parsed.entries.empty() && !parsed.hlsManifest)fail("No media entries found in playlist");result.append_attribute("warnings")=static_cast<unsigned>(parsed.warnings);const auto declaredEpg=parsed.epgUrls;write(path,catalog(std::move(parsed),source,item.attribute("name").value()));storeEpgUrls(item,declaredEpg);save();prepareCachedEpg(cache/(key+".epg.xml"),path);
 // Existing v2 bindings use exact metadata identities: retain them until the
 // next refresh, rather than rematching against an incomplete cached guide.
 auto required=item.attribute("epgRefreshRequired");if(!required)required=item.append_attribute("epgRefreshRequired");required=true;save();unlink(legacyPath.c_str());return;}
 if(operation!="media-open")fail("Unsupported media operation");
 struct stat cached{};
 if(perCard&&lstat(path.c_str(),&cached)&&lstat(legacyPath.c_str(),&cached)){
  // Explicit open of a catalog imported from another card/installation. Rebuild
  // a missing prepared cache once in SD1 storage, never on the foreign card.
  lock.fd=storageWriteLock();const std::string source=item.attribute("source").value();validate(source);
  auto parsed=load(source,cache);if(parsed.entries.empty()&&!parsed.hlsManifest)fail("No media entries found in playlist");
  write(path,catalog(std::move(parsed),source,item.attribute("name").value()));
 }
 const auto readable=lstat(path.c_str(),&cached)==0?path:legacyPath;
 const auto data=readCatalog(readable);result.append_attribute("catalog")=readable.c_str();result.append_attribute("entries")=static_cast<unsigned>(data.entries.size());
}
}
