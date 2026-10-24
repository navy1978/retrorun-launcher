#include "ManualProvider.h"
#include <curl/curl.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <sys/resource.h>
#include <unistd.h>
#include <fcntl.h>
#include <csignal>
#include <fstream>
#include <memory>
#include <stdexcept>
#include <algorithm>
#include <array>
#include <cerrno>
#include <sstream>
#include <iostream>
#include <cstdlib>
#include <sys/file.h>
namespace manuals {
namespace fs=std::filesystem;
volatile sig_atomic_t cancelRequested=0;
namespace {
void cancel(int){cancelRequested=1;}
std::string argument(const std::map<std::string,std::string>& args,const char* key,const std::string& fallback={}){auto it=args.find(key);return it==args.end()?fallback:it->second;}
void fail(const char* message){throw std::runtime_error(message);}
bool trustedUrl(const std::string& url){
 std::unique_ptr<CURLU,decltype(&curl_url_cleanup)> parsed(curl_url(),curl_url_cleanup);if(!parsed || curl_url_set(parsed.get(),CURLUPART_URL,url.c_str(),0)!=CURLUE_OK)return false;
 char* host=nullptr;char* scheme=nullptr;char* user=nullptr;char* port=nullptr;
 curl_url_get(parsed.get(),CURLUPART_HOST,&host,0);curl_url_get(parsed.get(),CURLUPART_SCHEME,&scheme,0);curl_url_get(parsed.get(),CURLUPART_USER,&user,0);curl_url_get(parsed.get(),CURLUPART_PORT,&port,0);
 const std::string h=host?host:"",s=scheme?scheme:"";const bool valid=s=="https" && !user && (!port || std::string(port)=="443") && (h=="screenscraper.fr" || (h.size()>17 && h.compare(h.size()-17,17,".screenscraper.fr")==0));
 curl_free(host);curl_free(scheme);curl_free(user);curl_free(port);return valid;
}
struct Sink {FILE* file=nullptr;std::string text;std::size_t bytes=0,limit=0;bool oversized=false;};
size_t writeBytes(char* data,size_t size,size_t count,void* opaque){auto& sink=*static_cast<Sink*>(opaque);if(size && count>SIZE_MAX/size)return 0;const auto n=size*count;if(n>sink.limit-sink.bytes){sink.oversized=true;return 0;}sink.bytes+=n;if(sink.file)return fwrite(data,1,n,sink.file);sink.text.append(data,n);return n;}
int progress(void*,curl_off_t,curl_off_t,curl_off_t,curl_off_t){return cancelRequested?1:0;}
std::string request(std::string url,std::size_t limit,FILE* output=nullptr){
 for(unsigned redirect=0;redirect<5;++redirect){
  if(!trustedUrl(url))fail("Manual service returned an invalid download address");
  std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> curl(curl_easy_init(),curl_easy_cleanup);if(!curl)fail("Manual service unavailable");Sink sink;sink.file=output;sink.limit=limit;
  curl_easy_setopt(curl.get(),CURLOPT_URL,url.c_str());curl_easy_setopt(curl.get(),CURLOPT_PROTOCOLS,CURLPROTO_HTTPS);curl_easy_setopt(curl.get(),CURLOPT_FOLLOWLOCATION,0L);curl_easy_setopt(curl.get(),CURLOPT_CONNECTTIMEOUT,10L);curl_easy_setopt(curl.get(),CURLOPT_TIMEOUT,90L);curl_easy_setopt(curl.get(),CURLOPT_NOSIGNAL,1L);curl_easy_setopt(curl.get(),CURLOPT_USERAGENT,"RetroRun manuals/1");
  curl_easy_setopt(curl.get(),CURLOPT_WRITEFUNCTION,writeBytes);curl_easy_setopt(curl.get(),CURLOPT_WRITEDATA,&sink);curl_easy_setopt(curl.get(),CURLOPT_MAXFILESIZE_LARGE,curl_off_t(limit));curl_easy_setopt(curl.get(),CURLOPT_NOPROGRESS,0L);curl_easy_setopt(curl.get(),CURLOPT_XFERINFOFUNCTION,progress);
  const auto code=curl_easy_perform(curl.get());long status=0;curl_easy_getinfo(curl.get(),CURLINFO_RESPONSE_CODE,&status);
  // Do not log curl error buffers or authenticated URLs.
  if(cancelRequested)fail("Manual request cancelled");if(sink.oversized || code==CURLE_FILESIZE_EXCEEDED)fail("Manual exceeds the supported file size");
  if(code==CURLE_COULDNT_RESOLVE_HOST || code==CURLE_COULDNT_CONNECT)fail("Network unavailable");if(code==CURLE_OPERATION_TIMEDOUT)fail("Manual service timed out");if(code!=CURLE_OK)fail("Manual service temporarily unavailable. Please try again later.");
  if(status>=300 && status<400){char* next=nullptr;curl_easy_getinfo(curl.get(),CURLINFO_REDIRECT_URL,&next);if(!next || !trustedUrl(next))fail("Manual service returned an invalid download address");url=next;if(output){fflush(output);if(ftruncate(fileno(output),0) || fseek(output,0,SEEK_SET))fail("Cannot store manual");}continue;}
  if(status==429)fail("Manual service rate limit reached. Please try again later.");if(status==401 || status==403)fail("Manual service access is temporarily restricted");if(status==404)fail("No manual found.");if(status!=200)fail("Manual service temporarily unavailable. Please try again later.");return sink.text;
 }
 fail("Manual service temporarily unavailable. Please try again later.");return {};
}
void cleanInterruptedStages(const fs::path& folder){
 std::error_code error;unsigned count=0;
 for(fs::directory_iterator it(folder,error),end;!error && it!=end && count++<256;it.increment(error)){
  const auto name=it->path().filename().string();const std::string prefix=".manual-download-";
  if(name.rfind(prefix,0)!=0)continue;const auto dash=name.find('-',prefix.size());if(dash==std::string::npos)continue;
  const auto text=name.substr(prefix.size(),dash-prefix.size());if(text.empty() || text.find_first_not_of("0123456789")!=std::string::npos)continue;
  unsigned long pid=0;try{pid=std::stoul(text);}catch(...){continue;}if(pid<=1 || pid>2147483647UL)continue;
  if(kill(pid_t(pid),0)==0 || errno!=ESRCH)continue;struct stat info{};
  if(!lstat(it->path().c_str(),&info) && S_ISREG(info.st_mode) && info.st_uid==geteuid())unlink(it->path().c_str());
 }
}
struct Temporary {
 fs::path path;FILE* file=nullptr;
 explicit Temporary(const fs::path& folder){fs::create_directories(folder);cleanInterruptedStages(folder);std::string pattern=(folder/(".manual-download-"+std::to_string(getpid())+"-XXXXXX")).string();std::vector<char> bytes(pattern.begin(),pattern.end());bytes.push_back(0);const int fd=mkstemp(bytes.data());if(fd<0)fail("Cannot store manual");path=bytes.data();file=fdopen(fd,"w+b");if(!file){close(fd);unlink(path.c_str());fail("Cannot store manual");}}
 ~Temporary(){if(file)fclose(file);if(!path.empty())unlink(path.c_str());}
 void finish(){if(fflush(file) || fsync(fileno(file)))fail("Cannot store manual");}
};
Preferences preferences(const fs::path& path){Preferences out;pugi::xml_document xml;std::error_code e;if(fs::file_size(path,e)>65536 || e)return out;if(!xml.load_file(path.c_str()))return out;auto root=xml.child("launcher");out.online=root.child("manualsOnline").text().as_bool(true);out.preferred=root.child_value("manualsPreferredLanguage");if(out.preferred.empty())out.preferred=root.child("language").text().as_string("en");out.fallback=root.child("manualsFallbackLanguage").text().as_string("en");if(out.fallback.empty())out.fallback=root.child("language").text().as_string("en");out.region=root.child("manualsRegion").text().as_string("eu");out.noticeVersion=root.child("manualsLegalNoticeVersion").text().as_uint(0);return out;}
void loadAccount(Credentials& c,const fs::path& path){struct stat info{};if(lstat(path.c_str(),&info))return;if(!S_ISREG(info.st_mode) || (info.st_mode&0077) || info.st_uid!=geteuid() || info.st_size>4096)fail("ScreenScraper account storage permissions are invalid");pugi::xml_document xml;if(!xml.load_file(path.c_str()))fail("ScreenScraper account storage is invalid");c.user=xml.child("account").child_value("username");c.userPassword=xml.child("account").child_value("password");}
fs::path pdfTool(const char* name){
 const char* configured=std::getenv("RETRORUN_PDF_TOOLS");fs::path folder=configured?configured:"/usr/bin";
 if(!folder.is_absolute())fail("Manual viewer configuration is invalid");return folder/name;
}
// Optional external PDF adapter. No PDF library is linked into SDL or the backend.
std::string execute(const std::vector<std::string>& args){
 int pipes[2];if(pipe(pipes))fail("Manual viewer unavailable in this build");const auto pid=fork();if(pid<0){close(pipes[0]);close(pipes[1]);fail("Manual viewer unavailable in this build");}
 if(pid==0){if(const char* library=std::getenv("RETRORUN_PDF_LIBRARY_PATH")){if(!fs::path(library).is_absolute())_exit(127);setenv("LD_LIBRARY_PATH",library,1);}
 dup2(pipes[1],STDOUT_FILENO);close(pipes[0]);close(pipes[1]);const int null=open("/dev/null",O_WRONLY);if(null>=0){dup2(null,STDERR_FILENO);close(null);}rlimit memory{256*1024*1024,256*1024*1024},cpu{15,15},file{16*1024*1024,16*1024*1024};setrlimit(RLIMIT_AS,&memory);setrlimit(RLIMIT_CPU,&cpu);setrlimit(RLIMIT_FSIZE,&file);std::vector<char*> argv;for(const auto& arg:args)argv.push_back(const_cast<char*>(arg.c_str()));argv.push_back(nullptr);execv(argv[0],argv.data());_exit(127);}
 close(pipes[1]);std::string output;char buffer[2048];ssize_t n;while((n=read(pipes[0],buffer,sizeof(buffer)))>0){if(output.size()+n<=65536)output.append(buffer,n);else{kill(pid,SIGKILL);break;}}close(pipes[0]);int status=0;while(waitpid(pid,&status,0)<0 && errno==EINTR){}if(cancelRequested)fail("Manual request cancelled");if(!WIFEXITED(status) || WEXITSTATUS(status))fail("Manual cannot be rendered by this build");return output;
}
fs::path mupdfTool(){
 const char* configured=std::getenv("RETRORUN_MANUAL_VIEWER");fs::path result=configured?configured:"/usr/bin/retrorun-manual-viewer";
 if(!result.is_absolute())fail("Manual viewer configuration is invalid");return result;
}
bool useMuPdf(){const char* selected=std::getenv("RETRORUN_PDF_RENDERER");return (!selected || std::string(selected)!="poppler") && access(mupdfTool().c_str(),X_OK)==0;}
bool validPageBitmap(const fs::path& path){
 std::error_code e;const auto size=fs::file_size(path,e);if(e || size<54 || size>16*1024*1024)return false;
 std::ifstream in(path,std::ios::binary);unsigned char header[26];if(!in.read(reinterpret_cast<char*>(header),sizeof(header)))return false;
 unsigned w=0,h=0;
 if(header[0]=='B' && header[1]=='M'){
  const auto little=[&](int n){return uint32_t(header[n])|(uint32_t(header[n+1])<<8)|(uint32_t(header[n+2])<<16)|(uint32_t(header[n+3])<<24);};
  w=little(18);auto signedHeight=little(22);h=(signedHeight&0x80000000u)?~signedHeight+1:signedHeight;
  if(!w || !h || uint64_t(w)*h>4*1024*1024)return false;
  return size>=54+uint64_t((w*3+3)&~3u)*h;
 }
 const unsigned char png[]={137,80,78,71,13,10,26,10};if(!std::equal(std::begin(png),std::end(png),header))return false;
 const auto big=[&](int n){return(uint32_t(header[n])<<24)|(uint32_t(header[n+1])<<16)|(uint32_t(header[n+2])<<8)|header[n+3];};w=big(16);h=big(20);
 return w && h && uint64_t(w)*h<=4*1024*1024;
}
void prunePages(const fs::path& folder,const fs::path& current,const fs::path& metadata){
 std::error_code e;unsigned count=0;std::vector<fs::path> images,infos;
 for(fs::directory_iterator it(folder,e),end;!e && it!=end && count++<128;it.increment(e)){
  const auto name=it->path().filename().string();if(name.size()<65 || name.substr(0,64).find_first_not_of("0123456789abcdef")!=std::string::npos)continue;
  const auto ext=it->path().extension().string();if((ext==".bmp" || ext==".png") && it->path()!=current)images.push_back(it->path());else if(ext==".info" && it->path()!=metadata)infos.push_back(it->path());
 }
 const auto trim=[&](std::vector<fs::path>& files,std::size_t keep){
  std::sort(files.begin(),files.end(),[](const auto& first,const auto& second){std::error_code a,b;return fs::last_write_time(first,a)>fs::last_write_time(second,b);});
  for(std::size_t i=keep;i<files.size();++i){std::error_code ignored;fs::remove(files[i],ignored);}
 };
 trim(images,2);trim(infos,15); // At most three page bitmaps, sixteen tiny counts.
}
void renderPage(pugi::xml_node result,const std::map<std::string,std::string>& args){
 const fs::path pdf=argument(args,"--path"),folder=fs::path(argument(args,"--cache"))/"pages";
 if(!validPdf(pdf))fail("Manual PDF is missing or invalid");
 const bool mupdf=useMuPdf();if(!mupdf && (access(pdfTool("pdftoppm").c_str(),X_OK) || access(pdfTool("pdfinfo").c_str(),X_OK)))fail("Manual viewer unavailable in this build");
 fs::create_directories(folder);
 const auto key=cacheKey(Game{"manual:"+fs::canonical(pdf).string(),"",fs::canonical(pdf),fs::canonical(pdf.parent_path())});
 const auto metadata=folder/(key+".info");unsigned pages=0;std::error_code e;
 const auto infoSize=fs::file_size(metadata,e);if(!e && infoSize<32){std::ifstream info(metadata);info>>pages;}
 if(!pages || pages>2000){
  const auto info=mupdf?execute({mupdfTool().string(),"--info",pdf.string()}):execute({pdfTool("pdfinfo").string(),pdf.string()});
  if(mupdf){std::istringstream count(info);count>>pages;}
  else{std::istringstream lines(info);std::string line;while(std::getline(lines,line))if(line.rfind("Pages:",0)==0){std::istringstream count(line.substr(6));count>>pages;}}
  if(!pages || pages>2000)fail("Manual has an unsupported page count");
  Temporary data(folder);const auto count=std::to_string(pages);if(fwrite(count.data(),1,count.size(),data.file)!=count.size())fail("Cannot store manual page count");data.finish();fs::rename(data.path,metadata);
 }
 unsigned page=1;try{std::size_t used=0;const auto text=argument(args,"--offset","1");page=std::stoul(text,&used);if(used!=text.size())page=0;}catch(...){page=0;}if(!page || page>pages)fail("Manual page unavailable");
 const auto scale=argument(args,"--percent","100");if(scale!="100" && scale!="200")fail("Unsupported manual zoom level");const std::string edge=scale=="200"?"2048":"1024";
 const std::string extension=mupdf?".bmp":".png";
 const auto destination=folder/(key+"-"+std::to_string(page)+"-"+edge+"-"+(mupdf?"mupdf":"poppler")+extension);
 const bool cached=validPageBitmap(destination);
 if(!cached){
  Temporary stage(folder);const auto prefix=stage.path.string()+"-page";struct Cleanup{std::string file;~Cleanup(){unlink(file.c_str());}}cleanup{prefix+extension};
  if(mupdf)execute({mupdfTool().string(),"--render",pdf.string(),std::to_string(page),edge,cleanup.file});
  else execute({pdfTool("pdftoppm").string(),"-f",std::to_string(page),"-l",std::to_string(page),"-singlefile","-scale-to",edge,"-png",pdf.string(),prefix});
  if(!validPageBitmap(cleanup.file))fail("Manual page rendering failed");fs::rename(cleanup.file,destination);
 }
 fs::last_write_time(destination,fs::file_time_type::clock::now(),e);prunePages(folder,destination,metadata);
 result.append_attribute("image")=destination.c_str();result.append_attribute("scale")=scale=="200"?2:1;result.append_attribute("page")=page;result.append_attribute("pages")=pages;result.append_attribute("status")="page";result.append_attribute("renderer")=mupdf?"MuPDF":"Poppler";result.append_attribute("cached")=cached;
}
}
fs::path downloadToCache(const Candidate& candidate,const fs::path& cached,Download download){
 if(validPdf(cached))return cached;
 const auto folder=cached.parent_path();Temporary stage(folder);download(candidate.url,stage.file);stage.finish();
 if(cancelRequested)fail("Manual request cancelled");
 if(!validPdf(stage.path) || fs::file_size(stage.path)>64*1024*1024)fail("Downloaded manual is empty or invalid");
 const int lock=open((folder/".manual.lock").c_str(),O_CREAT|O_RDWR|O_NOFOLLOW,0600);if(lock<0)fail("Cannot publish downloaded manual");
 struct Unlock{int fd;~Unlock(){close(fd);}}unlock{lock};if(flock(lock,LOCK_EX))fail("Cannot publish downloaded manual");
 if(!validPdf(cached))fs::rename(stage.path,cached);
 const int directory=open(folder.c_str(),O_RDONLY|O_DIRECTORY);if(directory>=0){fsync(directory);close(directory);}return cached;
}
void handle(pugi::xml_node result,const std::map<std::string,std::string>& args){
 cancelRequested=0;signal(SIGTERM,cancel);const auto operation=argument(args,"--operation");
 if(operation=="manual-page"){renderPage(result,args);return;}
 const auto prefs=preferences(argument(args,"--preferences"));auto credentials=buildCredentials();const fs::path config=argument(args,"--preferences"),account=config.parent_path()/"screenscraper-account.xml";
 if(operation=="manual-account"){
  if(argument(args,"--enabled")=="false"){std::error_code e;fs::remove(account,e);if(e)fail("Cannot remove optional ScreenScraper account");result.append_attribute("status")="account";result.append_attribute("account")=false;return;}
  std::string payload;char c;while(std::cin.get(c)){if(payload.size()>=4096)fail("Account request is too large");payload+=c;}
  pugi::xml_document xml;const bool valid=xml.load_buffer(payload.data(),payload.size());std::fill(payload.begin(),payload.end(),'\0');
  const auto entry=xml.child("account");const std::string name=entry.attribute("username").value(),password=entry.attribute("password").value();
  if(!valid || name.empty() || name.size()>128 || password.empty() || password.size()>256)fail("Invalid optional ScreenScraper account");
  pugi::xml_document stored;auto node=stored.append_child("account");node.append_child("username").text().set(name.c_str());node.append_child("password").text().set(password.c_str());
  Temporary stage(account.parent_path());std::ostringstream output;stored.save(output,"",pugi::format_raw);const auto text=output.str();if(fwrite(text.data(),1,text.size(),stage.file)!=text.size())fail("Cannot store optional ScreenScraper account");stage.finish();fs::rename(stage.path,account);
  result.append_attribute("status")="account";result.append_attribute("account")=true;return;
 }
 if(operation=="manual-status"){loadAccount(credentials,account);result.append_attribute("available")=credentials.available();result.append_attribute("account")=!credentials.user.empty();result.append_attribute("viewer")=useMuPdf() || (access(pdfTool("pdftoppm").c_str(),X_OK)==0 && access(pdfTool("pdfinfo").c_str(),X_OK)==0);result.append_attribute("renderer")=useMuPdf()?"MuPDF":"Poppler";return;}
 if(operation!="manual-find")fail("Unsupported manual operation");
 Game game{argument(args,"--system"),argument(args,"--game"),fs::canonical(argument(args,"--path")),fs::canonical(argument(args,"--root"))};
 LocalManualProvider local;auto found=local.find(game,prefs);if(!found.path.empty()){result.append_attribute("status")="ready";result.append_attribute("path")=found.path.c_str();result.append_attribute("provider")="Local";return;}
 const fs::path folder=argument(args,"--cache"),cached=folder/(cacheKey(game)+".pdf");if(validPdf(cached)){result.append_attribute("status")="ready";result.append_attribute("path")=cached.c_str();result.append_attribute("provider")="Cache";return;}
 if(!prefs.online){result.append_attribute("status")="disabled";return;}
 loadAccount(credentials,account);
 ScreenScraperManualProvider provider(std::move(credentials),[](const auto& url,std::size_t limit){return request(url,limit);});
 if(!provider.available()){result.append_attribute("status")="unconfigured";return;}
 found=provider.find(game,prefs);if(found.candidates.empty()){result.append_attribute("status")=found.status.c_str();return;}
 const auto selected=choose(std::move(found.candidates),prefs);if(prefs.noticeVersion<1){result.append_attribute("status")="notice";return;}
 downloadToCache(selected,cached,[](const std::string& url,FILE* file){request(url,64*1024*1024,file);});
 result.append_attribute("status")="ready";result.append_attribute("path")=cached.c_str();result.append_attribute("provider")="ScreenScraper";
}
}
