#include "TestService.h"
#include "TestCatalog.h"
#include "TestDownload.h"
#include "../BackupEvents.h"
#include "../StorageWriteLock.h"
#include "config/ESSystemsParser.h"
#include "launch/CoreServiceClient.h"
#include <fstream>
#include <algorithm>
#include <ctime>
#include <iostream>
#include <set>
#include <sstream>
#include <fcntl.h>
#include <sys/utsname.h>
#include <sys/stat.h>
#include <unistd.h>
namespace emulator_tests {
namespace fs=std::filesystem;
namespace {
std::string arg(const std::map<std::string,std::string>& a,const char* key){auto i=a.find(key);return i==a.end()?"":i->second;}
void safeTree(const fs::path& root,const fs::path& relative){auto current=root;for(const auto& component:relative){current/=component;std::error_code ec;if(fs::is_symlink(fs::symlink_status(current,ec)))throw std::runtime_error("Test storage contains a symbolic link");}}
bool load(pugi::xml_document& doc,const fs::path& path){std::error_code ec;if(fs::is_symlink(fs::symlink_status(path,ec)))throw std::runtime_error("Unsafe test state file");if(!fs::exists(path))return false;if(fs::file_size(path)>256*1024)throw std::runtime_error("Test state file too large");return doc.load_file(path.c_str());}
void save(pugi::xml_document& doc,const fs::path& path){
 std::ostringstream output;doc.save(output,"",pugi::format_raw);const auto bytes=output.str();if(bytes.size()>256*1024)throw std::runtime_error("Test state too large");
 auto pattern=path.string()+".XXXXXX";std::vector<char> tmp(pattern.begin(),pattern.end());tmp.push_back(0);int fd=mkstemp(tmp.data());if(fd<0)throw std::runtime_error("Cannot save test result");bool ok=true;std::size_t written=0;
 while(written<bytes.size()){auto n=write(fd,bytes.data()+written,bytes.size()-written);if(n<0 && errno==EINTR)continue;if(n<=0){ok=false;break;}written+=n;}if(fsync(fd))ok=false;close(fd);
 if(!ok || rename(tmp.data(),path.c_str())){unlink(tmp.data());throw std::runtime_error("Cannot publish test result");}
}
std::string identity(const fs::path& path){struct stat st{};if(stat(path.c_str(),&st))return {};return path.string()+":"+std::to_string(st.st_size)+":"+std::to_string(st.st_mtime);}
void log(const fs::path& state,const std::string& text){const auto path=state/"emulator-tests.log";std::error_code ec;if(fs::file_size(path,ec)>1024*1024 && !ec)fs::rename(path,state/"emulator-tests.previous.log",ec);std::ofstream f(path,std::ios::app);f<<"[TEST] "<<text<<'\n';}
}
void handle(pugi::xml_node out,const std::map<std::string,std::string>& args){
 auto catalogPath=arg(args,"--manifest");if(catalogPath.empty())catalogPath="/usr/share/retrorun/test-roms.json";const auto catalog=loadCatalog(catalogPath);
 const fs::path preferences=arg(args,"--preferences"),games=arg(args,"--root");if(preferences.empty() || games.empty() || !games.is_absolute())throw std::runtime_error("Game storage unavailable");
 safeTree(preferences,"test-suite");safeTree(games,".retrorun/test-roms");
 const auto state=preferences/"test-suite",storage=games/".retrorun/test-roms";fs::create_directories(state);pugi::xml_document results;if(!load(results,state/"results.xml"))results.append_child("results");auto records=results.child("results");if(!records)throw std::runtime_error("Invalid test results");
 const auto systems=ESSystemsParser().parse(arg(args,"--systems"));const auto op=arg(args,"--operation"),id=arg(args,"--key");
 struct Lock{int fd;~Lock(){if(fd>=0)close(fd);}}lock{op=="tests-download" || op=="tests-batch"?-1:storageWriteLock()};
 const auto corePath=arg(args,"--core");CoreServiceClient cores(corePath,arg(args,"--systems"),preferences/"retrorun-profiles.xml");
 auto record=[&](const Entry& e){auto r=records.find_child_by_attribute("test","id",e.id.c_str());if(!r){r=records.append_child("test");r.append_attribute("id")=e.id.c_str();}for(const char* key:{"system","name","systemName"})r.remove_attribute(key);r.append_attribute("system")=e.system.c_str();r.append_attribute("name")=e.name.c_str();auto sys=std::find_if(systems.begin(),systems.end(),[&](const auto& s){return s.name==e.system;});r.append_attribute("systemName")=sys!=systems.end() && !sys->fullName.empty()?sys->fullName.c_str():e.system.c_str();return r;};
 auto path=[&](const Entry& e){safeTree(storage,fs::path(e.system)/e.id);return storage/e.system/e.id/e.file;};
 auto available=[&](const Entry& e)->std::string{
  if(!e.available())return e.reason;
  auto sys=std::find_if(systems.begin(),systems.end(),[&](const System& s){return s.name==e.system;});if(sys==systems.end() || !sys->retroRun)return "Compatible system/core is not installed";
  struct utsname machine{};uname(&machine);if(!e.architectures.empty() && std::find(e.architectures.begin(),e.architectures.end(),machine.machine)==e.architectures.end())return "Test unavailable for this architecture";
  if(!e.devices.empty())return "Device-restricted tests are not supported by this build";
  try{if(!cores.available() || cores.query("resolve",e.system,path(e).string()).path.empty())return "Configured core unavailable";}catch(...){return "Configured core unavailable";}return {};
 };
 auto item=[&](const Entry& e){auto n=out.append_child("test");n.append_attribute("id")=e.id.c_str();n.append_attribute("system")=e.system.c_str();n.append_attribute("name")=e.name.c_str();n.append_attribute("description")=e.description.c_str();n.append_attribute("license")=e.license.c_str();n.append_attribute("source")=e.source.c_str();n.append_attribute("bios")=e.bios.c_str();n.append_attribute("rom")=path(e).c_str();auto why=available(e);n.append_attribute("reason")=why.c_str();auto status=why.empty()?(verified(path(e),e.payloadSha256)?"DOWNLOADED":"NOT DOWNLOADED"):"UNAVAILABLE";auto r=record(e);if(why.empty() && std::string(r.attribute("status").value())=="TEST FAILED")status="TEST FAILED";
  if(std::string(status)=="DOWNLOADED" && *r.attribute("status").value()){
   try{auto current=cores.query("resolve",e.system,path(e).string());if((identity(current.path)==r.attribute("identity").value() && e.payloadSha256==r.attribute("sha256").value()) || (std::string(r.attribute("status").value())=="TEST FAILED" && !*r.attribute("identity").value()))status=r.attribute("status").value();}catch(...){}
  }n.append_attribute("status")=status;for(const char* key:{"core","seconds","exit","signal","diagnostic"})n.append_attribute(key)=r.attribute(key).value();};
 if(op=="tests-list"){
  pugi::xml_document abandoned;if(load(abandoned,state/"pending.xml")){auto id=abandoned.child("run").attribute("id").value();for(const auto& e:catalog.entries)if(e.id==id){auto r=record(e);for(const char* key:{"status","core","seconds","exit","signal","diagnostic","identity","sha256"})r.remove_attribute(key);r.append_attribute("status")="TEST FAILED";r.append_attribute("diagnostic")="Test interrupted before returning to the launcher";}save(results,state/"results.xml");fs::remove(state/"pending.xml");fs::remove(state/"execution.xml");fs::remove(state/"batch.xml");}
  for(const auto& e:catalog.entries)if(safeName(e.file)){std::error_code ec;fs::remove(path(e).string()+".part",ec);fs::remove(path(e).string()+".payload.part",ec);}
  out.append_attribute("notice")=catalog.notice.c_str();
  for(const auto& sys:systems){auto n=out.append_child("system");n.append_attribute("id")=sys.name.c_str();n.append_attribute("name")=sys.fullName.c_str();}
  for(const auto& e:catalog.entries)item(e);
  return;
 }
 const auto batchPath=state/"batch.xml";
 if(op=="tests-cancel"){fs::remove(batchPath);for(const auto& e:catalog.entries){if(e.file.empty())continue;std::error_code ec;fs::remove(path(e).string()+".part",ec);fs::remove(path(e).string()+".payload.part",ec);}return;}
 if(op=="tests-batch"){
  pugi::xml_document batch;auto queue=batch.append_child("batch");queue.append_attribute("started")=static_cast<unsigned long long>(std::time(nullptr));std::set<std::string> selected;
  for(const auto& e:catalog.entries)if(available(e).empty() && selected.insert(e.system).second){
   auto queued=queue.append_child("test");queued.append_attribute("id")=e.id.c_str();
   backup_events::phase("download",e.name.c_str());std::uint64_t previous=UINT64_MAX;
   try{download(e,path(e).parent_path(),[&](std::uint64_t now,std::uint64_t total){auto percent=total?now*100/total:0;if(percent!=previous){previous=percent;std::cout<<"RETRORUN_PROGRESS "<<now<<' '<<total<<'\n'<<std::flush;}return true;});}
   catch(const std::exception& error){queued.append_attribute("done")=true;auto r=record(e);r.remove_attribute("status");r.append_attribute("status")="TEST FAILED";r.remove_attribute("diagnostic");r.append_attribute("diagnostic")=error.what();log(state,"system="+e.system+" download=failed");}
  }save(results,state/"results.xml");
  save(batch,batchPath);out.append_attribute("batch")=true;return;
 }
 if(op=="tests-next"){
  pugi::xml_document batch;if(!load(batch,batchPath))return;auto queue=batch.child("batch");pugi::xml_node next;for(auto test:queue.children("test"))if(!test.attribute("done").as_bool()){next=test;break;}
  if(next){out.append_attribute("next")=next.attribute("id").value();next.append_attribute("done")=true;save(batch,batchPath);}
  else{out.append_attribute("complete")=true;out.append_attribute("seconds")=static_cast<unsigned long long>(std::time(nullptr))-queue.attribute("started").as_ullong();for(auto test:queue.children("test")){auto r=records.find_child_by_attribute("test","id",test.attribute("id").value());if(r)out.append_copy(r);}fs::remove(batchPath);}return;
 }
 pugi::xml_document pending;const auto pendingPath=state/"pending.xml",receipt=state/"execution.xml";
 if(op=="tests-resume"){
  out.append_attribute("batch")=fs::exists(batchPath);
  if(load(pending,pendingPath)){auto run=pending.child("run");auto found=std::find_if(catalog.entries.begin(),catalog.entries.end(),[&](const Entry& e){return e.id==run.attribute("id").value();});if(found!=catalog.entries.end()){
   pugi::xml_document report;load(report,receipt);auto execution=report.child("execution");auto r=record(*found);const bool pass=execution.attribute("launched").as_bool() && execution.attribute("exit").as_int(-1)==0 && execution.attribute("signal").as_int()==0 && !execution.attribute("interrupted").as_bool() && execution.attribute("milliseconds").as_ullong()>=5000;
   for(const char* k:{"status","core","seconds","exit","signal","diagnostic","identity","sha256"})r.remove_attribute(k);
   r.append_attribute("identity")=run.attribute("identity").value();r.append_attribute("sha256")=run.attribute("sha256").value();
   r.append_attribute("status")=pass?"TEST PASSED":"TEST FAILED";r.append_attribute("core")=run.attribute("core").value();r.append_attribute("seconds")=execution.attribute("milliseconds").as_ullong()/1000;r.append_attribute("exit")=execution.attribute("exit").as_int(-1);r.append_attribute("signal")=execution.attribute("signal").as_int();r.append_attribute("diagnostic")=pass?"Launch test passed; emulation accuracy not assessed":"Launch failed, interrupted, or exited before 5 seconds";
   save(results,state/"results.xml");log(state,"system="+found->system+" rom="+found->id+" core="+run.attribute("core").value()+" launch="+(execution.attribute("launched").as_bool()?"success":"failed")+" runtime="+std::to_string(execution.attribute("milliseconds").as_ullong()/1000)+" exit_code="+std::to_string(execution.attribute("exit").as_int(-1))+" signal="+std::to_string(execution.attribute("signal").as_int())+" result="+(pass?"pass":"fail"));item(*found);
  }fs::remove(pendingPath);fs::remove(receipt);}return;
 }
 auto found=std::find_if(catalog.entries.begin(),catalog.entries.end(),[&](const Entry& e){return e.id==id;});if(found==catalog.entries.end())throw std::runtime_error("Unknown test");const auto& e=*found;
 if(op=="tests-delete"){if(!safeName(e.file))throw std::runtime_error("No downloaded test ROM");std::error_code ec;fs::remove(path(e),ec);if(ec)throw std::runtime_error("Cannot delete test ROM");records.remove_child(record(e));save(results,state/"results.xml");return;}
 if(op=="tests-failed"){auto r=record(e);for(const char* key:{"status","core","seconds","exit","signal","diagnostic","identity","sha256"})r.remove_attribute(key);r.append_attribute("status")="TEST FAILED";r.remove_attribute("diagnostic");r.append_attribute("diagnostic")=arg(args,"--value").c_str();save(results,state/"results.xml");return;}
 auto why=available(e);if(!why.empty())throw std::runtime_error(why);
 if(op=="tests-download"){
  std::uint64_t previous=UINT64_MAX;download(e,path(e).parent_path(),[&](std::uint64_t now,std::uint64_t total){auto percent=total?now*100/total:0;if(percent!=previous){previous=percent;std::cout<<"RETRORUN_PROGRESS "<<now<<' '<<total<<'\n'<<std::flush;}return true;});log(state,"system="+e.system+" rom="+e.id+" download=verified");item(e);return;
 }
 if(op=="tests-prepare"){
  if(!verified(path(e),e.payloadSha256))throw std::runtime_error("Test missing or checksum invalid; download it again");
  const auto selection=cores.query("prepare",e.system,path(e).string(),{},{},{},0,false);if(selection.firmware)throw std::runtime_error("Firmware required: configure this system before testing");if(!selection.launch)throw std::runtime_error("Normal core launch preparation failed");
  fs::remove(receipt);auto r=record(e);for(const char* key:{"status","core","seconds","exit","signal","diagnostic"})r.remove_attribute(key);save(results,state/"results.xml");auto run=pending.append_child("run");run.append_attribute("id")=e.id.c_str();run.append_attribute("core")=selection.launch->corePath.c_str();run.append_attribute("identity")=identity(selection.launch->corePath).c_str();run.append_attribute("sha256")=e.payloadSha256.c_str();save(pending,pendingPath);
  auto launch=out.append_child("launch");launch.append_attribute("directory")=selection.launch->workingDirectory.c_str();launch.append_attribute("core")=selection.launch->corePath.c_str();launch.append_attribute("system")=e.system.c_str();launch.append_attribute("rom")=path(e).c_str();launch.append_attribute("receipt")=receipt.c_str();for(const auto& a:selection.launch->arguments)launch.append_child("arg").text().set(a.c_str());log(state,"system="+e.system+" rom="+e.id+" launch=prepared");return;
 }
 throw std::runtime_error("Unknown test operation");
}
}
