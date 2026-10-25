#include "PreviewCache.h"
#include "InternetArchiveClient.h"
#include "../StorageWriteLock.h"
#include "../SafeText.h"
extern "C" {
#include "rc_api_common.h"
}
#include <curl/curl.h>
#include <algorithm>
#include <array>
#include <charconv>
#include <chrono>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <exception>
#include <memory>
#include <stdexcept>
#include <system_error>
#include <fcntl.h>
#include <dirent.h>
#include <signal.h>
#include <sys/stat.h>
#include <sys/statvfs.h>
#include <unistd.h>
#ifdef __linux__
#include <sys/syscall.h>
#endif
namespace internet_archive {
namespace {
namespace fs=std::filesystem;
constexpr std::size_t jsonLimit=4*1024*1024;
constexpr std::uint64_t fileLimit=8ULL*1024*1024*1024;
[[noreturn]] void fail(const char* text){throw std::runtime_error(text);}
std::string encoded(const std::string& text){
 std::string value;const char* hex="0123456789ABCDEF";
 for(unsigned char c:text)if((c>='a' && c<='z') || (c>='A' && c<='Z') || (c>='0' && c<='9') || c=='-' || c=='_' || c=='.' || c=='~')value+=c;
 else {value+='%';value+=hex[c>>4];value+=hex[c&15];}return value;
}
std::string clean(const std::string& text,std::size_t maximum=4096){
 std::string out;bool tag=false;
 for(unsigned char c:text){if(c=='<'){tag=true;continue;}if(c=='>'){tag=false;out+=' ';continue;}if(tag)continue;
  if(c>=32 && c!=127)out+=char(c);else if(c=='\n' || c=='\r' || c=='\t')out+=' ';
  if(out.size()>=maximum)break;
 }
 // Never return a partial UTF-8 code point at the truncation boundary.
 if(out.size()>=maximum){while(!out.empty() && (static_cast<unsigned char>(out.back())&0xc0)==0x80)out.pop_back();if(!out.empty() && static_cast<unsigned char>(out.back())>=0xc0)out.pop_back();}
 const auto first=out.find_first_not_of(' ');if(first==std::string::npos)return {};out.erase(0,first);out.erase(out.find_last_not_of(' ')+1);
 return out;
}
std::uint64_t integer(const std::string& text){std::uint64_t value=0;const auto parsed=std::from_chars(text.data(),text.data()+text.size(),value);if(text.empty() || parsed.ec!=std::errc{} || parsed.ptr!=text.data()+text.size())fail("Invalid Internet Archive response");return value;}
struct Json {
 rc_api_response_t data{};
 Json(){rc_buffer_init(&data.buffer);}~Json(){rc_buffer_destroy(&data.buffer);}
 void parse(const std::string& text,rc_json_field_t* fields,std::size_t count){
  if(!service_text::validUtf8(text))fail("Invalid Internet Archive response");
  if(text.empty() || text.size()>jsonLimit)fail("Internet Archive response is unavailable or too large");
  std::array<char,32> stack{};int depth=0;bool quoted=false,escape=false,done=false;
  for(unsigned char c:text){
   if(quoted){if(escape)escape=false;else if(c=='\\')escape=true;else if(c=='"')quoted=false;else if(c<32)fail("Invalid Internet Archive response");continue;}
   if(done && c!=' ' && c!='\r' && c!='\n' && c!='\t')fail("Invalid Internet Archive response");
   if(c=='"')quoted=true;
   else if(c=='{' || c=='['){if(depth==32)fail("Internet Archive response is too deeply nested");stack[depth++]=char(c);}
   else if(c=='}' || c==']'){if(!depth || stack[--depth]!=(c=='}'?'{':'['))fail("Invalid Internet Archive response");if(!depth)done=true;}
  }
  if(depth || quoted || !done)fail("Invalid Internet Archive response");
  rc_api_server_response_t response{text.c_str(),text.size(),200};
  if(rc_json_parse_server_response(&data,&response,fields,count)!=RC_OK || !data.succeeded)fail("Invalid Internet Archive response");
 }
 std::string scalar(const rc_json_field_t& field,std::size_t max=4096,bool plain=true){
  if(!field.value_start)return {};
  if(!plain && std::string_view(field.value_start,field.value_end-field.value_start).find("\\u0000")!=std::string_view::npos)return {};
  if(*field.value_start=='['){
   if(field.array_size>32 || field.value_end-field.value_start>16384)return {};
   const char** entries=nullptr;std::uint32_t count=0;std::string result;
   if(rc_json_get_optional_string_array(&entries,&count,&data,&field,field.name)!=RC_OK)return {};
   for(std::uint32_t i=0;i<count;++i){if(!entries[i])continue;if(!service_text::validUtf8(entries[i]))fail("Invalid Internet Archive response");if(!result.empty())result+=" · ";result+=clean(entries[i],max);if(result.size()>max)break;}return clean(result,max);
  }
  if(*field.value_start=='{')return {};
  const char* value=nullptr;rc_json_get_optional_string(&value,&data,&field,field.name,"");const std::string text=value?value:"";if(!service_text::validUtf8(text))fail("Invalid Internet Archive response");return plain?clean(text,max):(text.size()<=max?text:std::string{});
 }
 void object(rc_json_field_t& source,rc_json_field_t* fields,std::size_t count){if(!source.value_start || *source.value_start!='{' || !rc_json_get_required_object(fields,count,&data,&source,source.name))fail("Invalid Internet Archive response");}
};
#define JFIELD(name) RC_JSON_NEW_FIELD(name)
struct Http {const Sink& sink;std::exception_ptr failure;};
std::size_t receive(char* bytes,std::size_t size,std::size_t count,void* raw){
 auto& h=*static_cast<Http*>(raw);if(size && count>SIZE_MAX/size)return 0;
 try{h.sink(bytes,size*count);return size*count;}catch(...){h.failure=std::current_exception();return 0;}
}
struct Fd {int value=-1;explicit Fd(int n=-1):value(n){}~Fd(){if(value>=0)close(value);}Fd(const Fd&)=delete;Fd& operator=(const Fd&)=delete;};
// Walk every component with openat/O_NOFOLLOW; no external name can escape root.
int directories(int base,const fs::path& relative){
 int current=dup(base);if(current<0)fail("Download folder unavailable");
 for(const auto& part:relative){const auto name=part.string();if(name.empty() || name==".")continue;if(name==".." || name=="/"){close(current);fail("Invalid download folder");}
  if(mkdirat(current,name.c_str(),0700) && errno!=EEXIST){close(current);fail("Cannot create download folder");}
  const int next=openat(current,name.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);close(current);if(next<0)fail("Download folder contains a symbolic link or is unavailable");current=next;
 }return current;
}
void writeAll(int fd,const char* bytes,std::size_t size){while(size){const auto n=write(fd,bytes,size);if(n<0 && errno==EINTR)continue;if(n<=0)fail("Download failed; check free storage");bytes+=n;size-=static_cast<std::size_t>(n);}}
std::string argument(const std::map<std::string,std::string>& args,const char* name,const std::string& fallback={}){const auto it=args.find(name);return it==args.end()?fallback:it->second;}
void result(pugi::xml_node node,const Result& item){node.append_attribute("identifier")=item.identifier.c_str();node.append_attribute("title")=item.title.c_str();node.append_attribute("creator")=item.creator.c_str();node.append_attribute("date")=item.date.c_str();node.append_attribute("mediatype")=item.mediaType.c_str();}
}
void stream(const std::string& url,const Sink& sink){
 // Caller-generated URLs only; protocol/redirect restrictions remain enforced.
 if(url.rfind("https://archive.org/",0)!=0)fail("Invalid Internet Archive address");
 std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> curl(curl_easy_init(),curl_easy_cleanup);if(!curl)fail("Network unavailable");
 Http h{sink};curl_easy_setopt(curl.get(),CURLOPT_URL,url.c_str());curl_easy_setopt(curl.get(),CURLOPT_CONNECTTIMEOUT,10L);
 curl_easy_setopt(curl.get(),CURLOPT_TIMEOUT,url.find("/download/")!=std::string::npos?3600L:25L);
 curl_easy_setopt(curl.get(),CURLOPT_LOW_SPEED_LIMIT,100L);curl_easy_setopt(curl.get(),CURLOPT_LOW_SPEED_TIME,30L);
 curl_easy_setopt(curl.get(),CURLOPT_NOSIGNAL,1L);curl_easy_setopt(curl.get(),CURLOPT_FOLLOWLOCATION,1L);curl_easy_setopt(curl.get(),CURLOPT_MAXREDIRS,5L);
 curl_easy_setopt(curl.get(),CURLOPT_PROTOCOLS,CURLPROTO_HTTPS);curl_easy_setopt(curl.get(),CURLOPT_REDIR_PROTOCOLS,CURLPROTO_HTTPS);
 curl_easy_setopt(curl.get(),CURLOPT_FAILONERROR,1L);curl_easy_setopt(curl.get(),CURLOPT_USERAGENT,"RetroRunOS/0.1 InternetArchiveClient");
 curl_easy_setopt(curl.get(),CURLOPT_WRITEFUNCTION,receive);curl_easy_setopt(curl.get(),CURLOPT_WRITEDATA,&h);
 const auto code=curl_easy_perform(curl.get());long status=0;curl_easy_getinfo(curl.get(),CURLINFO_RESPONSE_CODE,&status);
 if(h.failure)std::rethrow_exception(h.failure);
 if(code==CURLE_OPERATION_TIMEDOUT)fail("Internet Archive request timed out");
 if(code==CURLE_COULDNT_RESOLVE_HOST || code==CURLE_COULDNT_CONNECT)fail("Network unavailable");
 if(status==429)fail("Too many requests; try again later");
 if(status==401 || status==403)fail("This file is not publicly available");
 if(status==404)fail("Internet Archive item or file not found");
 if(code!=CURLE_OK || status!=200)fail("Internet Archive service temporarily unavailable");
}
std::string fetch(const std::string& url){std::string text;stream(url,[&](const char* bytes,std::size_t n){if(n>jsonLimit-text.size())fail("Internet Archive response is too large");text.append(bytes,n);});return text;}
void InternetArchiveClient::validateIdentifier(const std::string& id){
 if(id.empty() || id.size()>100 || !((id[0]>='a' && id[0]<='z') || (id[0]>='A' && id[0]<='Z') || (id[0]>='0' && id[0]<='9')) || id.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_.-")!=std::string::npos)fail("Invalid Internet Archive identifier");
}
void InternetArchiveClient::validateFilename(const std::string& text){
 const fs::path path(text);if(text.empty() || text.size()>1024 || path.is_absolute() || text.find('\\')!=std::string::npos || text.back()=='/')fail("Invalid download filename");
 for(const auto& part:path){const auto name=part.string();if(name.empty() || name=="." || name==".." || name.size()>255 || name.rfind(".ia-download-",0)==0 || std::any_of(name.begin(),name.end(),[](unsigned char c){return c<32 || c==127;}))fail("Invalid download filename");}
 if(path.lexically_normal().string()!=text)fail("Invalid download filename");
}
std::string InternetArchiveClient::getDownloadUrl(const std::string& id,const std::string& file){validateIdentifier(id);validateFilename(file);std::string suffix;for(const auto& part:fs::path(file)){if(!suffix.empty())suffix+='/';suffix+=encoded(part.string());}return "https://archive.org/download/"+encoded(id)+"/"+suffix;}
Search InternetArchiveClient::search(const std::string& query,unsigned page,unsigned size)const{
 if(query.empty() || query.size()>1024 || std::any_of(query.begin(),query.end(),[](unsigned char c){return c<32 || c==127;}))fail("Enter a search query");
 if(!page || size<1 || size>25 || std::uint64_t(page)*size>10000)fail("Search page limit reached; refine the query");
 const auto text=fetch_("https://archive.org/advancedsearch.php?q="+encoded(query)+"&output=json&rows="+std::to_string(size)+"&page="+std::to_string(page)+"&fl[]=identifier&fl[]=title&fl[]=creator&fl[]=date&fl[]=year&fl[]=mediatype");
 Json json;rc_json_field_t fields[]={JFIELD("Success"),JFIELD("Error"),JFIELD("response"),JFIELD("error")};json.parse(text,fields,4);
 if(fields[3].value_start)fail("Internet Archive could not process this query");
 rc_json_field_t response[]={JFIELD("numFound"),JFIELD("docs")};json.object(fields[2],response,2);
 Search found;found.page=page;found.total=integer(json.scalar(response[0]));if(found.total>1000000000000ULL)fail("Invalid Internet Archive search response");
 if(!response[1].value_start || *response[1].value_start!='[' || response[1].array_size>size)fail("Invalid Internet Archive search response");
 rc_json_iterator_t entries{response[1].value_start+1,response[1].value_end};rc_json_field_t row[]={JFIELD("identifier"),JFIELD("title"),JFIELD("creator"),JFIELD("date"),JFIELD("year"),JFIELD("mediatype")};
 while(rc_json_get_array_entry_object(row,6,&entries)){
  Result item{json.scalar(row[0],100),json.scalar(row[1]),json.scalar(row[2]),json.scalar(row[3]),json.scalar(row[5])};if(item.date.empty())item.date=json.scalar(row[4]);
  try{validateIdentifier(item.identifier);}catch(...){continue;}if(item.title.empty())item.title=item.identifier;found.results.push_back(std::move(item));
 }return found;
}
Item InternetArchiveClient::getItemMetadata(const std::string& id)const{
 validateIdentifier(id);const auto text=fetch_("https://archive.org/metadata/"+encoded(id));
 if(text=="[]" || text=="{}")fail("Internet Archive item not found");
 Json json;rc_json_field_t fields[]={JFIELD("Success"),JFIELD("Error"),JFIELD("metadata"),JFIELD("files"),JFIELD("error")};json.parse(text,fields,5);if(fields[4].value_start)fail("Internet Archive item unavailable");
 rc_json_field_t metadata[]={JFIELD("title"),JFIELD("creator"),JFIELD("date"),JFIELD("mediatype"),JFIELD("description"),JFIELD("licenseurl"),JFIELD("rights")};json.object(fields[2],metadata,7);
 Item item;item.summary={id,json.scalar(metadata[0]),json.scalar(metadata[1]),json.scalar(metadata[2]),json.scalar(metadata[3])};if(item.summary.title.empty())item.summary.title=id;
 item.description=json.scalar(metadata[4],12000);item.license=json.scalar(metadata[5]);item.rights=json.scalar(metadata[6]);
 if(fields[3].value_start){if(*fields[3].value_start!='[' || fields[3].array_size>10000)fail("Internet Archive file list is too large");
  rc_json_iterator_t entries{fields[3].value_start+1,fields[3].value_end};rc_json_field_t row[]={JFIELD("name"),JFIELD("size"),JFIELD("format")};
  while(rc_json_get_array_entry_object(row,3,&entries)){
   File file;file.name=json.scalar(row[0],1024,false);file.format=json.scalar(row[2],256);const auto size=json.scalar(row[1],32);
   // Invalid names remain visible, but may never be downloaded.
   if(file.name.empty() || std::any_of(file.name.begin(),file.name.end(),[](unsigned char c){return c<32 || c==127;}))continue;if(!size.empty())try{file.bytes=integer(size);file.sizeKnown=true;}catch(...){}
   item.files.push_back(std::move(file));
  }
 }return item;
}
fs::path InternetArchiveClient::download(const Item& item,const File& file,const fs::path& root,Progress progress)const{
 validateIdentifier(item.summary.identifier);validateFilename(file.name);
 if(!root.is_absolute() || root.lexically_normal()==root.root_path())fail("Invalid downloads directory");
 if(file.sizeKnown && file.bytes>fileLimit)fail("File exceeds the 8 GiB download limit");
 Fd lock(storageWriteLock());Fd slash(open("/",O_RDONLY|O_DIRECTORY|O_CLOEXEC));Fd base(directories(slash.value,root.relative_path()));
 Fd folder(directories(base.value,fs::path(item.summary.identifier)/fs::path(file.name).parent_path()));
 struct stat existing{};const auto name=fs::path(file.name).filename().string();
 if(fstatat(folder.value,name.c_str(),&existing,AT_SYMLINK_NOFOLLOW)==0 || errno!=ENOENT)fail("A file with this name already exists; remove the existing download before retrying");
 // One private staging directory for all items. Holding the shared writer
 // lock proves that no earlier transfer is active, so a later download can
 // reclaim interrupted data even when the user selects a different item.
 Fd staging(directories(base.value,".ia-staging"));
 if(DIR* raw=fdopendir(dup(staging.value))){
  std::unique_ptr<DIR,int(*)(DIR*)> iterator(raw,closedir);unsigned visited=0;
  while(const auto* entry=readdir(raw)){
   if(++visited>4096)break;const std::string candidate=entry->d_name;
   if(candidate.rfind(".ia-download-",0)!=0)continue;
   struct stat st{};if(fstatat(staging.value,candidate.c_str(),&st,AT_SYMLINK_NOFOLLOW) || !S_ISREG(st.st_mode))continue;
   unlinkat(staging.value,candidate.c_str(),0);
  }
 }
 struct statvfs space{};if(fstatvfs(folder.value,&space))fail("Cannot check download storage");
 const std::uint64_t free=std::uint64_t(space.f_bavail)*space.f_frsize;
 if(file.sizeKnown && file.bytes>free)fail("Not enough free storage for this download");
 const auto maximum=std::min(fileLimit,free);const auto temp=".ia-download-"+std::to_string(getpid());
 // Interrupted downloads never acquire the final filename. Another request
 // cannot replace either the staging entry or an existing completed file.
 Fd output(openat(staging.value,temp.c_str(),O_CREAT|O_EXCL|O_WRONLY|O_NOFOLLOW|O_CLOEXEC,0600));
 if(output.value<0)fail("Cannot create download file");
 struct Temporary{int dir;std::string name;~Temporary(){unlinkat(dir,name.c_str(),0);}} cleanup{staging.value,temp};
 std::uint64_t received=0;auto last=std::chrono::steady_clock::now()-std::chrono::seconds(1);
 if(progress)progress(0,file.sizeKnown?file.bytes:0);
 stream_(getDownloadUrl(item.summary.identifier,file.name),[&](const char* bytes,std::size_t size){
  if(size>maximum-received || (file.sizeKnown && size>file.bytes-received))fail("Download exceeds its declared size or available storage");
  writeAll(output.value,bytes,size);received+=size;const auto now=std::chrono::steady_clock::now();
  if(progress && now-last>=std::chrono::milliseconds(250)){last=now;progress(received,file.sizeKnown?file.bytes:0);}
 });
 if(file.sizeKnown && received!=file.bytes)fail("Download incomplete; no file was installed");
 if(fsync(output.value))fail("Cannot save downloaded file");
 // Linux renameat2(RENAME_NOREPLACE) also works on exFAT and never
 // exposes an empty completed filename or overwrites a concurrent user file.
 bool published=false;
#ifdef SYS_renameat2
 if(syscall(SYS_renameat2,staging.value,temp.c_str(),folder.value,name.c_str(),1)==0)published=true;
 else if(errno!=ENOSYS && errno!=EINVAL && errno!=EOPNOTSUPP)fail("Cannot publish download without replacing an existing file");
#endif
 if(!published && linkat(staging.value,temp.c_str(),folder.value,name.c_str(),0))fail("Cannot publish download atomically on this filesystem");
 if(progress)progress(received,file.sizeKnown?file.bytes:0);
 return root/item.summary.identifier/file.name;
}
fs::path InternetArchiveClient::preview(const Item& item,const File& file,Progress progress)const{
 validateIdentifier(item.summary.identifier);validateFilename(file.name);
 constexpr std::uint64_t maximum=16*1024*1024;
 if(file.sizeKnown && file.bytes>maximum)fail("Image unavailable or too large");
 const auto path=previewPath(getppid()),part=path+".part";unlink(part.c_str());
 Fd output(open(part.c_str(),O_CREAT|O_EXCL|O_WRONLY|O_NOFOLLOW|O_CLOEXEC,0600));if(output.value<0)fail("Cannot create image preview");
 struct Cleanup{std::string path;~Cleanup(){unlink(path.c_str());}} cleanup{part};
 std::uint64_t received=0;auto last=std::chrono::steady_clock::now()-std::chrono::seconds(1);
 if(progress)progress(0,file.sizeKnown?file.bytes:0);
 stream_(getDownloadUrl(item.summary.identifier,file.name),[&](const char* bytes,std::size_t size){
  if(size>maximum-received || (file.sizeKnown && size>file.bytes-received))fail("Image unavailable or too large");
  writeAll(output.value,bytes,size);received+=size;const auto now=std::chrono::steady_clock::now();if(progress && now-last>=std::chrono::milliseconds(200)){last=now;progress(received,file.sizeKnown?file.bytes:0);}
 });
 if(!received || (file.sizeKnown && received!=file.bytes))fail("Image preview download incomplete");
 if(fsync(output.value) || rename(part.c_str(),path.c_str()))fail("Cannot save image preview");
 if(progress)progress(received,file.sizeKnown?file.bytes:0);return path;
}
fs::path downloadDirectory(const fs::path& preferences,const fs::path& gamesRoot){
 if(!gamesRoot.empty()){if(!gamesRoot.is_absolute() || gamesRoot.lexically_normal()==gamesRoot.root_path())fail("Game storage unavailable");return gamesRoot/"download";}
 const auto config=preferences.parent_path();if(!config.is_absolute())fail("Downloads configuration unavailable");
 if(config.parent_path().filename()==".config")return config.parent_path().parent_path()/"downloads/internet-archive";
 return config/"downloads/internet-archive";
}
void handle(pugi::xml_node root,const std::map<std::string,std::string>& args,InternetArchiveClient client){
 const auto op=argument(args,"--operation");
 if(op=="archive-status"){root.append_attribute("directory")=downloadDirectory(argument(args,"--preferences"),argument(args,"--root")).c_str();return;}
 if(op=="archive-search"){
  const auto page=integer(argument(args,"--page","1"));if(page>400)fail("Search page limit reached; refine the query");
  auto found=client.search(argument(args,"--query"),static_cast<unsigned>(page));root.append_attribute("total")=found.total;root.append_attribute("page")=found.page;
  for(const auto& item:found.results)result(root.append_child("item"),item);return;
 }
 if(op=="archive-local"){
  const auto id=argument(args,"--identifier"),name=argument(args,"--filename");
  InternetArchiveClient::validateIdentifier(id);InternetArchiveClient::validateFilename(name);
  const auto directory=downloadDirectory(argument(args,"--preferences"),argument(args,"--root"));
  Fd slash(open("/",O_RDONLY|O_DIRECTORY|O_CLOEXEC));
  // A cache probe is read-only: missing directories are never created.
  Fd folder(dup(slash.value));const auto relative=(directory/fs::path(id)/fs::path(name).parent_path()).relative_path();
  for(const auto& part:relative){if(part.empty())continue;if(part=="." || part=="..")fail("Invalid download path");int next=openat(folder.value,part.c_str(),O_RDONLY|O_DIRECTORY|O_NOFOLLOW|O_CLOEXEC);if(next<0){root.append_attribute("found")=false;return;}close(folder.value);folder.value=next;}
  Fd file(openat(folder.value,fs::path(name).filename().c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC));struct stat info{};
  const bool found=file.value>=0 && !fstat(file.value,&info) && S_ISREG(info.st_mode);
  root.append_attribute("found")=found;if(found)root.append_attribute("path")=(directory/id/name).c_str();return;
 }
 const auto id=argument(args,"--identifier");auto item=client.getItemMetadata(id);
 if(op=="archive-item"){
  result(root,item.summary);root.append_attribute("description")=item.description.c_str();root.append_attribute("license")=item.license.c_str();root.append_attribute("rights")=item.rights.c_str();
  const auto page=integer(argument(args,"--page","1"));if(!page || page>400)fail("Invalid file-list page");
  root.append_attribute("total")=static_cast<unsigned long long>(item.files.size());root.append_attribute("page")=page;
  for(std::size_t i=(page-1)*25;i<std::min(item.files.size(),std::size_t(page)*25);++i){const auto& file=item.files[i];auto node=root.append_child("file");node.append_attribute("name")=file.name.c_str();node.append_attribute("format")=file.format.c_str();if(file.sizeKnown)node.append_attribute("bytes")=file.bytes;}
 }else if(op=="archive-download" || op=="archive-preview"){
  const auto filename=argument(args,"--filename");const auto found=std::find_if(item.files.begin(),item.files.end(),[&](const File& f){return f.name==filename;});if(found==item.files.end())fail("Selected file is no longer available");
  const auto preferences=argument(args,"--preferences");pugi::xml_document settings;
  if(!settings.load_file(preferences.c_str()) || settings.child("launcher").child("archiveNoticeVersion").text().as_uint()<1)fail("Please acknowledge the Internet Archive download notice first");
  const auto directory=downloadDirectory(preferences,argument(args,"--root"));const auto progress=[](std::uint64_t bytes,std::uint64_t total){std::printf("RETRORUN_PROGRESS %llu %llu\n",static_cast<unsigned long long>(bytes),static_cast<unsigned long long>(total));std::fflush(stdout);};
  const auto path=op=="archive-preview"?client.preview(item,*found,progress):client.download(item,*found,directory,progress);
  root.append_attribute("path")=path.c_str();
 }else fail("Unsupported Internet Archive operation");
}
}
