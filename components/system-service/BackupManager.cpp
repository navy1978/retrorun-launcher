#include "BackupManager.h"
#include "BackupRestore.h"
#include "BackupEvents.h"
#include "BackupLog.h"
#include "CloudAccounts.h"
#include "RcloneProcess.h"
#include "../../src/model/BackupOptions.h"
#include <filesystem>
#include <algorithm>
#include <set>
#include <fstream>
#include <memory>
#include <chrono>
#include <ctime>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
namespace backup_manager {
namespace {
namespace fs=std::filesystem;
using Args=std::map<std::string,std::string>;
struct Backup{
 std::string id,device="RetroRun",categories,account,accountName,relative,hash;fs::path manifest;
 std::uint64_t created=0,bytes=0;unsigned files=0;bool cloud=false,managed=false,readable=true;
};
std::string arg(const Args& args,const char* key){auto it=args.find(key);return it==args.end()?std::string{}:it->second;}
struct Temp{
 fs::path path;
 Temp(){auto name=(fs::temp_directory_path()/"rr-backup-meta-XXXXXX").string();auto* p=mkdtemp(name.data());if(!p)throw std::runtime_error("Cannot read backup information.");path=p;}
 ~Temp(){std::error_code e;fs::remove_all(path,e);}
};
bool relative(const std::string& name){
 if(name.empty() || name.size()>1024 || fs::path(name).is_absolute() || fs::path(name).lexically_normal().string()!=name || name.find_first_of("\\\r\n:")!=std::string::npos)return false;
 for(const auto& part:fs::path(name))if(part==".." || part=="." || part.string().rfind(".retrorun-",0)==0)return false;return true;
}
void describe(Backup& backup){
 pugi::xml_document d;auto result=d.append_child("result");
 try{
  backup_restore::handle(result,{{"--operation","backup-describe"},{"--manifest",backup.manifest.string()}});
  backup.device=result.attribute("device").as_string("RetroRun");if(!service_text::validUtf8(backup.device) || backup.device.size()>80)backup.device="RetroRun";
  backup.categories=result.attribute("categories").value();backup.created=result.attribute("created").as_ullong();backup.bytes=result.attribute("bytes").as_ullong();backup.files=result.attribute("count").as_uint();backup.managed=result.attribute("managed").as_bool();backup.hash=result.attribute("manifestHash").value();
 }catch(const std::exception&){backup.readable=false;backup.hash=result.attribute("manifestHash").value();backup_log::write("Backup metadata is unreadable",backup.id);}
}
void append(pugi::xml_node parent,const Backup& b){
 auto node=parent.append_child("backup");node.append_attribute("id")=b.id.c_str();node.append_attribute("device")=b.device.c_str();
 node.append_attribute("created")=static_cast<unsigned long long>(b.created);node.append_attribute("bytes")=static_cast<unsigned long long>(b.bytes);node.append_attribute("count")=b.files;
 node.append_attribute("categories")=b.categories.c_str();node.append_attribute("managed")=b.managed;node.append_attribute("readable")=b.readable;
 node.append_attribute("location")=b.cloud?b.accountName.c_str():"Local";node.append_attribute("cloud")=b.cloud;node.append_attribute("account")=b.account.c_str();
}
std::vector<Backup> local(const Args& args){
 std::vector<Backup> result;const fs::path games=arg(args,"--root"),settings=arg(args,"--preferences");
 std::vector<fs::path> roots{games/"backups",games,settings,settings.parent_path().parent_path()/"backups"};
 std::set<fs::path> seen,visited;unsigned inspected=0;
 for(const auto& root:roots){std::error_code e;if(!fs::is_directory(fs::symlink_status(root,e)))continue;
  const auto canonical=fs::canonical(root,e);if(e || !visited.insert(canonical).second)continue;
  for(fs::directory_iterator i(canonical,fs::directory_options::skip_permission_denied,e),end;i!=end && !e;i.increment(e)){
   if(++inspected>2048 || result.size()>=256)break;const auto name=i->path().filename().string();
   if(name.empty() || name.front()=='.' || !fs::is_directory(i->symlink_status(e)))continue;
   const auto manifest=i->path()/"manifest.xml";struct stat st{};if(lstat(manifest.c_str(),&st) || !S_ISREG(st.st_mode) || st.st_size>1024*1024 || !seen.insert(manifest).second)continue;
   Backup b;b.manifest=manifest;b.created=st.st_mtime>0?st.st_mtime:0;b.id=cloud::fingerprint(manifest.string());describe(b);
   // A changed manifest changes the selection token, so stale dialogs cannot
   // restore a different backup silently.
   b.id=cloud::fingerprint(manifest.string()+"\n"+b.hash);result.push_back(std::move(b));
  }
 }
 std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){return a.created>b.created;});return result;
}
std::uint64_t isoTime(const std::string& text){std::tm tm{};if(text.size()<20 || !strptime(text.substr(0,19).c_str(),"%Y-%m-%dT%H:%M:%S",&tm))return 0;
 const auto value=timegm(&tm);if(value<0)return 0;return value;}
std::vector<Backup> remote(const Args& args,cloud::RcloneApi& api,const cloud::Account& account){
 api.stop(); // Catalog/transfer CLI runs without a second idle rclone process.
 std::vector<Backup> result;backup_events::phase("listing","Looking for cloud backups...");
 const auto config=arg(args,"--config");
 const auto text=backup_restore::rcloneRun(config,{"lsjson","--recursive","--max-depth","4","--files-only","--include","**/manifest.xml","--",account.remote+":"},1024*1024);
 ServiceJson json("{\"items\":"+text+"}");Temp temporary;unsigned index=0;
 for(const auto& value:json.array("items",256)){
  const auto item=value.object("value");const auto path=item.get("Path");if(!relative(path) || fs::path(path).filename()!="manifest.xml" || item.number("Size")>1024*1024)continue;
  Backup b;b.cloud=true;b.account=account.key;b.accountName=account.name;b.relative=fs::path(path).parent_path().string();b.created=isoTime(item.get("ModTime"));
  b.id=cloud::fingerprint(account.key+"\n"+path);b.manifest=temporary.path/("manifest-"+std::to_string(index++));
  try{
   const auto manifest=backup_restore::rcloneRun(config,{"cat","--count","1048577","--",account.remote+":"+path},1024*1024);
   const int fd=open(b.manifest.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_CLOEXEC,0600);if(fd<0)throw std::runtime_error("Cannot read backup information.");
   std::size_t used=0;while(used<manifest.size()){auto n=::write(fd,manifest.data()+used,manifest.size()-used);if(n<0 && errno==EINTR)continue;if(n<=0){close(fd);throw std::runtime_error("Cannot read backup information.");}used+=n;}close(fd);
   const auto remoteTime=b.created;describe(b);if(!b.managed)b.created=remoteTime;
  }catch(const std::exception&){b.readable=false;}
  b.id=cloud::fingerprint(account.key+"\n"+path+"\n"+b.hash);b.manifest.clear();result.push_back(std::move(b));
 }
 std::sort(result.begin(),result.end(),[](const auto& a,const auto& b){return a.created>b.created;});return result;
}
Backup findLocal(const Args& args){for(auto b:local(args))if(b.id==arg(args,"--key"))return b;throw std::runtime_error("This backup changed or is no longer available. Open the backup list again.");}
Backup findRemote(const Args& args,cloud::RcloneApi& api,cloud::Account& selected){
 selected=cloud::account(api,arg(args,"--config"),arg(args,"--service"));for(auto b:remote(args,api,selected))if(b.id==arg(args,"--key"))return b;
 throw std::runtime_error("This cloud backup changed or is no longer available. Refresh the list.");
}
Backup fetch(const Args& args,const Backup& remoteBackup,const cloud::Account& a){
 backup_events::phase("downloading","Downloading backup...");pugi::xml_document d;auto node=d.append_child("result");
 backup_restore::handle(node,{{"--operation","backup-fetch"},{"--config",arg(args,"--config")},{"--service",a.remote},{"--path",remoteBackup.relative},{"--target-root",arg(args,"--root")}});
 Backup localBackup=remoteBackup;localBackup.cloud=false;localBackup.manifest=node.attribute("manifest").value();describe(localBackup);
 if(localBackup.hash!=remoteBackup.hash)throw std::runtime_error("The cloud backup changed. Open the backup list again.");return localBackup;
}
}
bool handles(const std::string& operation){
 static const std::set<std::string> actions{"backup-status","backup-list","backup-list-cloud","backup-create","backup-details","backup-check","backup-remove","backup-send","backup-apply"};
 return actions.count(operation)!=0;
}
void handle(pugi::xml_node out,const Args& args,std::istream&){
 const auto operation=arg(args,"--operation"),config=arg(args,"--config");backup_log::configure(config);backup_log::write(operation,arg(args,"--key"));
 if(operation=="backup-status"){
  backup_restore::handle(out,{{"--operation","backup-recover"},{"--root",arg(args,"--root")},{"--preferences",arg(args,"--preferences")}});
  const fs::path games=arg(args,"--root"),settings=arg(args,"--preferences");
  for(const auto& c:backupCategories){auto node=out.append_child("category");node.append_attribute("id")=c.id;node.append_attribute("label")=c.label;
   auto path=c.id==std::string("runtime")?settings.parent_path()/"retrorun":c.id==std::string("launcher")?settings:games/(c.id==std::string("states")?"saves":c.id);
   std::error_code e;bool available=fs::is_directory(fs::symlink_status(path,e));
   if(c.id==std::string("runtime"))available=fs::is_regular_file(fs::symlink_status(path/"retrorun.cfg",e));
   if(c.id==std::string("states"))available=available || fs::is_directory(fs::symlink_status(games/"states",e));
   node.append_attribute("available")=available;node.append_attribute("selected")=c.selected;
  }
  try{cloud::privateConfig(config);cloud::RcloneApi api(config);for(const auto& a:cloud::accounts(api,config)){auto n=out.append_child("account");n.append_attribute("id")=a.key.c_str();n.append_attribute("name")=a.name.c_str();}}catch(const std::exception&){out.append_attribute("cloudUnavailable")=true;}
  return;
 }
 if(operation=="backup-list"){for(const auto& b:local(args))append(out,b);return;}
 if(operation=="backup-list-cloud"){
  cloud::RcloneApi api(config);auto a=cloud::account(api,config,arg(args,"--service"));for(const auto& b:remote(args,api,a))append(out,b);return;
 }
 if(operation=="backup-create"){
  pugi::xml_document d;auto result=d.append_child("result");auto request=args;request["--operation"]="backup-create-selected";backup_restore::handle(result,request);
  Backup b;b.manifest=result.attribute("manifest").value();describe(b);b.id=cloud::fingerprint(b.manifest.string()+"\n"+b.hash);
  if(!arg(args,"--service").empty()){
   cloud::RcloneApi api(config);auto a=cloud::account(api,config,arg(args,"--service"));api.stop();backup_events::phase("uploading","Uploading backup...");
   backup_restore::handle(result,{{"--operation","backup-upload"},{"--manifest",b.manifest.string()},{"--key",b.hash},{"--config",config},{"--service",a.remote},{"--path","retrorun/backups/"+b.manifest.parent_path().filename().string()}});
   out.append_attribute("localCopy")=true;
  }
  append(out,b);return;
 }
 Backup b;cloud::Account a;std::unique_ptr<cloud::RcloneApi> api;
 if(arg(args,"--value")=="cloud"){
  api=std::make_unique<cloud::RcloneApi>(config);b=findRemote(args,*api,a);
 }else b=findLocal(args);
 if(operation=="backup-details"){append(out,b);return;}
 if(operation=="backup-remove"){
  if(arg(args,"--overwrite")!="true")throw std::runtime_error("Confirm before deleting a backup.");
  if(b.cloud){
   // Delete only manifest-listed payload, never purge an account/folder that
   // might also contain unrelated user documents.
   Temp temporary;const auto prefix=a.remote+":"+(b.relative.empty()?"":b.relative+"/");
   const auto text=backup_restore::rcloneRun(config,{"cat","--count","1048577","--",prefix+"manifest.xml"},1024*1024);
   if(cloud::fingerprint(text)!=b.hash)throw std::runtime_error("This cloud backup changed. Refresh the list.");
   const auto path=temporary.path/"manifest.xml";{std::ofstream file(path);file<<text;if(!file)throw std::runtime_error("Cannot read backup information.");}
   pugi::xml_document d;auto n=d.append_child("result");
   // Malformed manifests are not allowed to name files for deletion.
   // Remove only their catalog entry, leaving any unknown objects untouched.
   try{backup_restore::handle(n,{{"--operation","backup-inspect"},{"--manifest",path.string()}});}
   catch(const std::exception&){while(n.first_child())n.remove_child(n.first_child());}
   api=std::make_unique<cloud::RcloneApi>(config);
   auto erase=[&](const std::string& name){
    try{api->call("operations/deletefile","{\"fs\":"+ServiceJson::quote(a.remote+":")+",\"remote\":"+ServiceJson::quote((b.relative.empty()?"":b.relative+"/")+name)+"}");}
    catch(const cloud::Error& e){if(e.code!="not-found")throw;}
   };
   for(auto file:n.children("file"))if(!file.attribute("directory").as_bool())erase("files/"+std::string(file.attribute("path").value()));
   erase("manifest.xml");
  }else backup_restore::handle(out,{{"--operation","backup-delete-bundle"},{"--root",b.manifest.parent_path().parent_path().string()},{"--path",b.manifest.parent_path().filename().string()},{"--key",b.hash}});
  return;
 }
 if(!b.readable)throw std::runtime_error("This backup is damaged or incomplete.");
 if(b.cloud)b=fetch(args,b,a);
 if(operation=="backup-check"){
  backup_restore::handle(out,{{"--operation","backup-verify"},{"--manifest",b.manifest.string()},{"--key",b.hash}});return;
 }
 if(operation=="backup-send"){
  if(arg(args,"--overwrite")!="true")throw std::runtime_error("Confirm before uploading a backup.");
  cloud::RcloneApi target(config);auto destination=cloud::account(target,config,arg(args,"--service"));target.stop();backup_events::phase("uploading","Uploading backup...");
  backup_restore::handle(out,{{"--operation","backup-upload"},{"--manifest",b.manifest.string()},{"--key",b.hash},{"--config",config},{"--service",destination.remote},{"--path","retrorun/backups/backup-"+b.id.substr(0,24)}});return;
 }
 if(operation=="backup-apply"){
  if(arg(args,"--overwrite")!="true")throw std::runtime_error("Confirm before restoring a backup.");
  // Implemented by the category transaction layer; old untyped bundles use an
  // isolated recovery folder rather than guessing which live files they replace.
  auto request=args;request["--manifest"]=b.manifest.string();request["--key"]=b.hash;request["--operation"]="backup-restore-managed";backup_restore::handle(out,request);return;
 }
 throw std::runtime_error("Unknown backup action.");
}
}
