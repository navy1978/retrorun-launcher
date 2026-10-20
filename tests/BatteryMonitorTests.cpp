#include "platform/BatteryMonitor.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>
namespace fs=std::filesystem;
static void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
static void put(const fs::path& path,const std::string& text){std::ofstream(path)<<text<<'\n';}
int main(){
 const auto root=fs::temp_directory_path()/("retrorun-battery-test-"+std::to_string(getpid()));
 struct Cleanup{fs::path path;~Cleanup(){std::error_code e;fs::remove_all(path,e);}} cleanup{root};
 try {
  const auto battery=root/"battery",checkpoint=root/"run/alerts";
  fs::create_directories(battery);
  auto sample=[&](const std::string& capacity,const std::string& status){put(battery/"capacity",capacity);put(battery/"status",status);};
  using Power=BatteryStatus::Power;
  sample("21","Discharging");require(readBatteryStatus(battery).power==Power::Discharging,"Discharging parse failed");
  BatteryMonitor monitor;monitor.initialize(100,battery,checkpoint);
  require(!monitor.poll(5099) && !monitor.poll(5100),"First sample timing or normal charge wrong");
  sample("20","Discharging");require(!monitor.poll(35099),"Battery sampled too often");
  require(monitor.poll(35100)==20,"20% alert missing");
  sample("21","Discharging");require(!monitor.poll(65100),"Battery bounce must not rearm");
  sample("19","Discharging");require(!monitor.poll(95100),"Threshold repeated in same process");
  BatteryMonitor returned;returned.initialize(0,battery,checkpoint);
  require(!returned.poll(5000),"Return from game/restart repeated threshold");
  sample("10","Discharging");require(returned.poll(35000)==10,"10% alert missing");
  sample("5","Discharging");require(returned.poll(65000)==5,"5% alert missing");
  sample("0","Discharging");require(!returned.poll(95000),"Critical warning repeated");
  sample("22","Charging");require(!returned.poll(125000),"Charging must suppress warnings");
  sample("20","Discharging");require(!returned.poll(155000),"Small recharge must not rearm 20% warning");
  sample("23","Charging");require(!returned.poll(185000),"Recharge generated warning");
  sample("20","Discharging");require(returned.poll(215000)==20,"Recovered threshold must rearm");
  sample("100","Full");require(readBatteryStatus(battery).power==Power::External && !returned.poll(245000),"Full battery parse/rearm failed");
  sample("4","Discharging");require(returned.poll(275000)==5,"Large drop must emit only most urgent threshold");
  require(!returned.poll(305000),"Large drop left lower-priority alerts pending");
  sample("5","Not charging");require(readBatteryStatus(battery).power==Power::External,"Multiword power state parse failed");

  const auto other=root/"other-alerts";
  BatteryMonitor low;sample("4","Discharging");low.initialize(0,battery,other);
  require(low.poll(5000)==5 && !low.poll(35000),"Already-low startup must notify once at most urgent threshold");
  BatteryMonitor lowReturn;lowReturn.initialize(0,battery,other);require(!lowReturn.poll(5000),"Critical state did not survive GUI restart");
  BatteryMonitor bad;
  bad.initialize(0,battery,root/"unwritten-alerts");
  for(const char* invalid:{"-1","101","4garbage","unknown"}) {
   sample(invalid,"Discharging");require(readBatteryStatus(battery).percent==-1,"Invalid capacity accepted");
  }
  std::uint32_t time=5000;
  for(const char* power:{"Unknown","","unexpected","Charging","Full","Not charging"}) {
   sample("1",power);require(!bad.poll(time),"Unknown/external power generated alert");time+=30000;
  }
  fs::remove(battery/"status");require(!bad.poll(time),"Missing power status generated alert");time+=30000;
  sample("1","Discharging");fs::remove(battery/"capacity");require(!bad.poll(time),"Missing capacity generated alert");
  sample("4","Discharging");put(other,"7 trailing garbage");
  BatteryMonitor corrupt;corrupt.initialize(0,battery,other);require(corrupt.poll(5000)==5,"Corrupt checkpoint suppressed warnings");
  put(other,"999");corrupt.initialize(0,battery,other);require(corrupt.poll(5000)==5,"Out-of-range checkpoint accepted");
  const auto blocked=root/"file";put(blocked,"not a directory");
  BatteryMonitor failedSave;failedSave.initialize(0,battery,blocked/"alerts");
  require(failedSave.poll(5000)==5 && !failedSave.poll(35000),"Checkpoint failure must preserve in-process deduplication");
  BatteryMonitor wrap;sample("20","Discharging");wrap.initialize(0xfffffff0u,battery,root/"wrap-alerts");
  require(!wrap.poll(4983) && wrap.poll(4984)==20,"Battery interval failed across tick wrap");
  std::cout<<"Battery thresholds, power states, hysteresis, timing, checkpoint and restart deduplication passed\n";
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
