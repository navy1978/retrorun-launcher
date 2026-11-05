#include "platform/PowerSupply.h"
#include "platform/BatteryMonitor.h"
#include "ui/PowerDiagnostics.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <cmath>
#include <unistd.h>
namespace fs=std::filesystem;
static void check(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
static bool near(std::optional<double> actual,double expected){return actual&&std::abs(*actual-expected)<.00001;}
static void put(const fs::path& p,const std::string& value){fs::create_directories(p.parent_path());std::ofstream(p)<<value<<'\n';}
static void copyTree(const fs::path& from,const fs::path& to){fs::create_directories(to);fs::copy(from,to,fs::copy_options::recursive|fs::copy_options::overwrite_existing);}
static std::string row(const PowerDiagnosticRows& rows,const std::string& label){for(std::size_t i=0;i<rows.labels.size();++i)if(rows.labels[i]==label)return rows.values[i];return {};}
static void print(const PowerDiagnosticRows& rows){for(std::size_t i=0;i<rows.labels.size();++i)std::cout<<rows.labels[i]<<"  "<<rows.values[i]<<'\n';}
int main(int argc,char** argv){
 const auto temp=fs::temp_directory_path()/("retrorun-power-"+std::to_string(getpid()));
 struct Cleanup {fs::path root;~Cleanup(){std::error_code e;fs::remove_all(root,e);}}cleanup{temp};
 try {
  check(argc>=2,"fixture root argument required");const fs::path fixtures=argv[1];
  PowerSupplyReader reader(fixtures/"rg351mp-discharging");const auto info=reader.sample(0);
  check(info.batteryDetected&&info.battery.capacityPercent==48,"real discharge capacity");
  check(info.battery.status=="Discharging"&&info.battery.health=="Good","real states");
  check(near(info.battery.voltageVolts,3.598)&&near(info.battery.currentAmps,-.349)&&near(info.battery.powerWatts,-1.255702),"signed units/power");
  check(near(info.battery.fullCapacityMah,3380)&&!info.battery.remainingCapacityMah,"counter must not be remaining charge");
  check(!info.battery.capabilities.temperature&&!info.battery.capabilities.cycleCount&&!info.battery.capabilities.timeToEmpty&&!info.battery.capabilities.timeToFull,"invented capabilities");
  check(info.acOnline==false&&info.usbOnline==false&&!info.externalOnline,"offline power");
  for(const auto& s:info.sources)check(near(s.maxVoltageVolts,4.2)&&near(s.maxCurrentAmps,2),"source limits normalization");
  BatteryMonitor discharge;discharge.initialize(0,fixtures/"rg351mp-discharging",temp/"checkpoint");discharge.setDiagnosticsActive(true,0);
  for(unsigned t=0;t<60000;t+=1000){discharge.poll(t);check(!discharge.statistics().estimatedRuntimeHours,"runtime shown before stable minute");}
  discharge.poll(60000);check(near(discharge.statistics().averageCurrentAmps,-.349)&&near(discharge.statistics().estimatedRuntimeHours,3380*.48/349),"runtime fallback average");
  check(discharge.statistics().samples==60,"ring capacity");
  auto rows=powerDiagnosticRows(discharge.information(),discharge.statistics());
  check(row(rows,"Voltage")=="3.598 V"&&row(rows,"Current")=="-349 mA"&&row(rows,"Power Draw")=="1.26 W","discharge presentation");
  check(row(rows,"Source")=="Battery"&&row(rows,"AC Connected")=="No"&&row(rows,"Estimated Runtime")=="~4h 39m","source/runtime presentation");
  check(row(rows,"Temperature").empty()&&row(rows,"Cycles").empty()&&row(rows,"Time to Full").empty(),"unsupported rows shown");
  std::cout<<"REAL DISCHARGING FIXTURE\n";print(rows);
  PowerSupplyReader charging(fixtures/"rg351mp-charging");const auto c=charging.sample(0);
  check(c.battery.capacityPercent==74&&near(c.battery.currentAmps,.829)&&near(c.battery.voltageVolts,3.744)&&near(c.battery.powerWatts,3.103776),"real charging units");
  check(c.acOnline==true&&c.usbOnline==false&&!c.battery.remainingCapacityMah,"charging source/counter");
  rows=powerDiagnosticRows(c,{});check(row(rows,"Current")=="+829 mA"&&row(rows,"Charge Power")=="3.10 W"&&row(rows,"Source")=="AC Adapter"&&row(rows,"Max Current")=="2.00 A","charging presentation");
  check(row(rows,"Estimated Runtime").empty(),"charging runtime");std::cout<<"REAL CHARGING FIXTURE\n";print(rows);
  const auto root=temp/"mutable";copyTree(fixtures/"rg351mp-discharging",root);
  BatteryMonitor monitor;monitor.initialize(0,root,temp/"other-checkpoint");monitor.setDiagnosticsActive(true,0);
  for(unsigned t=0;t<=60000;t+=1000)monitor.poll(t);
  check(monitor.statistics().estimatedRuntimeHours.has_value(),"mutable estimate missing");
  put(root/"ac/online","1");monitor.poll(61000);check(!monitor.statistics().estimatedRuntimeHours&&!monitor.statistics().runtimeSupported,"AC transition stale estimate");
  put(root/"battery/status","Charging");put(root/"battery/current_now","829000");monitor.poll(62000);check(!monitor.statistics().estimatedRuntimeHours&&monitor.statistics().samples==1,"charge transition did not reset");
  put(root/"ac/online","0");put(root/"battery/status","Discharging");put(root/"battery/current_now","-349000");monitor.poll(63000);
  for(unsigned t=64000;t<=123000;t+=1000)monitor.poll(t);
  check(monitor.statistics().estimatedRuntimeHours.has_value(),"discharge recovery");
  monitor.poll(130000);check(!monitor.statistics().estimatedRuntimeHours,"sleep gap retained old estimate");
  monitor.setDiagnosticsActive(false,130001);const auto revision=monitor.revision();monitor.poll(131000);check(monitor.revision()==revision,"closed diagnostics sampled at 1Hz");
  fs::remove(root/"battery/current_now");PowerSupplyReader missingCurrent(root);auto partial=missingCurrent.sample(0);check(!partial.battery.currentAmps&&!partial.battery.powerWatts,"missing current fabricated");
  put(root/"battery/current_now","-349000");fs::remove(root/"battery/voltage_now");PowerSupplyReader missingVoltage(root);partial=missingVoltage.sample(0);check(partial.battery.currentAmps&&!partial.battery.voltageVolts&&!partial.battery.powerWatts,"missing voltage fabricated");
  put(root/"battery/voltage_now","3598000garbage");put(root/"battery/capacity","101");put(root/"battery/current_now","9223372036854775808");PowerSupplyReader malformed(root);partial=malformed.sample(0);check(!partial.battery.capacityPercent&&!partial.battery.currentAmps&&!partial.battery.voltageVolts,"malformed/overflow accepted");
  const auto odd=temp/"odd";put(odd/"pack-xyz/type","Battery");put(odd/"pack-xyz/present","1");put(odd/"pack-xyz/capacity","70");put(odd/"input-123/type","USB_C");put(odd/"input-123/online","1");put(odd/"input-123/voltage_max","5000000");put(odd/"input-123/current_max","2000");
  PowerSupplyReader unusual(odd);partial=unusual.sample(0);check(partial.battery.id=="pack-xyz"&&partial.battery.capacityPercent==70&&partial.usbOnline==true,"unusual names/type discovery");check(near(partial.sources[0].maxCurrentAmps,.002),"current-only heuristic incorrectly applied");
  put(odd/"pack-xyz/temp","314");put(odd/"pack-xyz/cycle_count","143");put(odd/"pack-xyz/time_to_full_now","4440");put(odd/"pack-xyz/status","Charging");unusual.invalidate();partial=unusual.sample(1000);check(near(partial.battery.temperatureCelsius,31.4)&&partial.battery.cycleCount==143&&near(partial.battery.timeToFullSeconds,4440),"optional capability units");
  rows=powerDiagnosticRows(partial,{});check(row(rows,"Time to Full")=="1h 14m","kernel time to full");
  put(odd/"another-pack/type","Battery");put(odd/"another-pack/capacity","80");put(odd/"another-pack/scope","Device");unusual.invalidate();check(unusual.sample(2000).battery.id=="pack-xyz","system battery priority");
  put(odd/"pack-xyz/present","0");check(unusual.sample(3000).battery.id=="another-pack","present battery selection");
  fs::remove_all(odd/"another-pack");check(!unusual.sample(4000).batteryDetected,"removed battery retained");
  PowerSupplyReader absent(temp/"absent");check(!absent.sample(0).batteryDetected,"missing sysfs fabricated battery");
  const auto uevent=temp/"uevent";put(uevent/"strange-pack/uevent","POWER_SUPPLY_TYPE=Battery\nPOWER_SUPPLY_CAPACITY=42\nPOWER_SUPPLY_STATUS=Discharging\nPOWER_SUPPLY_VOLTAGE_NOW=4000000\nPOWER_SUPPLY_CURRENT_NOW=-100000\nPOWER_SUPPLY_ENERGY_NOW=8000000\nPOWER_SUPPLY_TIME_TO_EMPTY_NOW=7200");
  PowerSupplyReader events(uevent);check(events.sample(0).battery.capacityPercent==42,"uevent-only discovery");
  BatteryMonitor kernel;kernel.initialize(0,uevent,temp/"kernel-checkpoint");kernel.setDiagnosticsActive(true,0);for(unsigned t=0;t<=60000;t+=1000)kernel.poll(t);check(near(kernel.statistics().estimatedRuntimeHours,2),"kernel TTE must take precedence");
  // Missing one property only removes that row; the primary/current sign survive.
  put(odd/"pack-xyz/present","1");put(odd/"pack-xyz/current_now","-1");put(odd/"pack-xyz/health","Overheat");unusual.invalidate();partial=unusual.sample(40000);check(near(partial.battery.currentAmps,-.000001),"small signed current altered");
  rows=powerDiagnosticRows(partial,{});bool warning=false;for(std::size_t i=0;i<rows.labels.size();++i)if(rows.labels[i]=="Health")warning=rows.decorations[i].tone==UtilityRowDecoration::Tone::Warning;check(warning,"kernel health severity");
  const auto priority=temp/"priority";copyTree(fixtures/"rg351mp-discharging",priority);
  auto estimate=[&]{BatteryMonitor m;m.initialize(0,priority,temp/"priority-alerts");m.setDiagnosticsActive(true,0);for(unsigned t=0;t<=60000;t+=1000)m.poll(t);return m.statistics().estimatedRuntimeHours;};
  put(priority/"battery/charge_now","1000000");put(priority/"battery/energy_now","1000000");
  check(near(estimate(),1000./349),"charge_now precedence");
  fs::remove(priority/"battery/charge_now");check(near(estimate(),1./1.255702),"energy_now must precede percentage fallback");
  fs::remove(priority/"battery/energy_now");check(near(estimate(),3380*.48/349),"full times percent fallback");
  put(priority/"battery/charge_now","999999999");PowerSupplyReader impossible(priority);check(!impossible.sample(0).battery.remainingCapacityMah,"implausible charge accepted");
  put(priority/"battery/current_now","-100000");put(priority/"battery/voltage_now","3000000");
  BatteryMonitor varied;varied.initialize(0,priority,temp/"varied-alerts");varied.setDiagnosticsActive(true,0);varied.poll(0);
  put(priority/"battery/current_now","-300000");put(priority/"battery/voltage_now","4000000");varied.poll(1000);
  check(near(varied.statistics().averageCurrentAmps,-.2)&&near(varied.statistics().averagePowerWatts,-.75),"average power must average sample products");
  for(unsigned t=2000;t<=62000;t+=1000)varied.poll(t);
  for(unsigned t=63000;t<=74000;t+=1000){put(priority/"battery/current_now",t%2000?"-5000000":"-10000");varied.poll(t);}
  check(!varied.statistics().estimatedRuntimeHours,"unstable load retained runtime");
  const auto only=temp/"only";put(only/"pack/type","Battery");put(only/"pack/current_now","-349000");
  PowerSupplyReader currentOnly(only);auto one=currentOnly.sample(0);check(one.batteryDetected&&near(one.battery.currentAmps,-.349)&&!one.battery.voltageVolts,"current-only battery disappeared");
  fs::remove(only/"pack/current_now");put(only/"pack/capacity","55");currentOnly.invalidate();one=currentOnly.sample(30000);check(one.batteryDetected&&one.battery.capacityPercent==55,"capacity-only battery");
  put(only/"external/type","Mains");put(only/"external/online","0");put(only/"second/type","Mains");currentOnly.invalidate();one=currentOnly.sample(31000);check(!one.acOnline.has_value(),"unknown source was claimed offline");
  put(only/"external/online","1");one=currentOnly.sample(32000);check(one.acOnline==true,"online source must override unknown");
  put(only/"pack/capacity"," 55 ");fs::permissions(only/"pack/capacity",fs::perms::none);
  one=currentOnly.sample(33000);if(access((only/"pack/capacity").c_str(),R_OK)!=0)check(!one.battery.capacityPercent,"unreadable property fabricated");
  fs::permissions(only/"pack/capacity",fs::perms::owner_read|fs::perms::owner_write);
  // Source and charge counter semantics never rely on status of an offline USB charger.
  const auto energy=temp/"energy";put(energy/"pack/type","Battery");put(energy/"pack/status","Discharging");put(energy/"pack/energy_now","3000000");put(energy/"pack/power_now","5000000");
  BatteryMonitor energyMonitor;energyMonitor.initialize(0,energy,temp/"energy-alerts");energyMonitor.setDiagnosticsActive(true,0);for(unsigned t=0;t<=60000;t+=1000)energyMonitor.poll(t);check(near(energyMonitor.statistics().estimatedRuntimeHours,.6),"energy-only runtime");
  // Tick wrap and no per-frame polling: revision only advances at sample cadence.
  BatteryMonitor wrap;wrap.initialize(0xfffffff0,fixtures/"rg351mp-discharging",temp/"wrap");wrap.setDiagnosticsActive(true,0xfffffff0);wrap.poll(0xfffffff0);auto first=wrap.revision();wrap.poll(983);check(wrap.revision()==first,"early/wrap detail sample");wrap.poll(984);check(wrap.revision()==first+1,"tick wrap detail sample missing");
  std::cout<<"Power discovery, capability, conversion, sign, transitions, ring, runtime, partial/malformed and presentation tests PASS\n";
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
