#include "PowerDiagnostics.h"
#include "i18n/Messages.h"
#include <cmath>
#include <iomanip>
#include <locale>
#include <sstream>
namespace {
std::string fixed(double value,int places){std::ostringstream out;out.imbue(std::locale::classic());out<<std::fixed<<std::setprecision(places)<<value;return out.str();}
std::string current(double amps,bool sign){auto value=std::abs(amps)<10?fixed(amps*1000,0)+" mA":fixed(amps,2)+" A";return sign&&amps>0?"+"+value:value;}
std::string duration(double seconds,bool estimate){const auto minutes=static_cast<unsigned>(std::lround(seconds/60));return (estimate?"~":"")+std::to_string(minutes/60)+"h "+std::to_string(minutes%60)+"m";}
}
PowerDiagnosticRows powerDiagnosticRows(const PowerInformation& info,const BatteryMonitor::Statistics& stats){
 PowerDiagnosticRows rows;using Tone=UtilityRowDecoration::Tone;
 auto add=[&](const char* label,std::string value={},Tone tone=Tone::Secondary,int percent=-1,bool section=false){rows.labels.emplace_back(tr(label));rows.values.push_back(std::move(value));rows.decorations.push_back({section,percent,tone});};
 add("BATTERY",{},Tone::Secondary,-1,true);
 const auto& b=info.battery;
 if(!info.batteryDetected)add("Battery",tr("Not detected"));
 else {
  add("Device",b.id);
  if(b.capacityPercent)add("Charge",std::to_string(*b.capacityPercent)+" %",BatteryMonitor::warningThreshold(*b.capacityPercent)?Tone::Warning:Tone::Secondary,*b.capacityPercent);
  if(!b.status.empty())add("Status",tr(b.status.c_str()),b.status=="Charging"||b.status=="Full"?Tone::Positive:Tone::Secondary);
  if(!b.health.empty())add("Health",tr(b.health.c_str()),b.health=="Good"?Tone::Positive:b.health=="Unknown"?Tone::Secondary:Tone::Warning);
  if(b.voltageVolts)add("Voltage",fixed(*b.voltageVolts,3)+" V");
  if(b.currentAmps)add("Current",current(*b.currentAmps,true));
  if(b.powerWatts)add(b.status=="Charging"?"Charge Power":b.status=="Discharging"?"Power Draw":"Battery Power",fixed(std::abs(*b.powerWatts),2)+" W");
  if(stats.averageCurrentAmps)add("Average Current",current(*stats.averageCurrentAmps,true));
  if(stats.averagePowerWatts)add("Average Power",fixed(std::abs(*stats.averagePowerWatts),2)+" W");
  if(b.fullCapacityMah)add("Full Capacity",fixed(*b.fullCapacityMah,0)+" mAh");
  if(b.remainingCapacityMah)add("Remaining Capacity",fixed(*b.remainingCapacityMah,0)+" mAh");
  if(b.energyFullWh)add("Full Energy",fixed(*b.energyFullWh,2)+" Wh");
  if(b.energyNowWh)add("Remaining Energy",fixed(*b.energyNowWh,2)+" Wh");
  if(b.temperatureCelsius)add("Temperature",fixed(*b.temperatureCelsius,1)+" °C");
  if(b.cycleCount)add("Cycles",std::to_string(*b.cycleCount));
  if(stats.runtimeSupported)add("Estimated Runtime",stats.estimatedRuntimeHours?duration(*stats.estimatedRuntimeHours*3600,true):tr("Calculating..."));
  if(b.status=="Charging"&&b.timeToFullSeconds)add("Time to Full",duration(*b.timeToFullSeconds,false));
 }
 add("POWER",{},Tone::Secondary,-1,true);
 std::string source;unsigned active=0;
 for(const auto& s:info.sources)if(s.online.value_or(false)){if(active++)source+=" + ";source+=s.kind==PowerSupplyKind::AC?tr("AC Adapter"):s.kind==PowerSupplyKind::USB?tr("USB"):s.id;}
 if(active>2)source=tr("Multiple sources");
 if(source.empty()&&info.batteryDetected&&b.status=="Discharging")source=tr("Battery");
 if(!source.empty())add("Source",source,active?Tone::Positive:Tone::Secondary);
 if(info.acOnline)add("AC Connected",tr(*info.acOnline?"Yes":"No"),*info.acOnline?Tone::Positive:Tone::Secondary);
 if(info.usbOnline)add("USB Connected",tr(*info.usbOnline?"Yes":"No"),*info.usbOnline?Tone::Positive:Tone::Secondary);
 for(const auto& s:info.sources){
  if(s.kind==PowerSupplyKind::Other && s.online)add("External source",s.id+": "+tr(*s.online?"Online":"Offline"),*s.online?Tone::Positive:Tone::Secondary);
  if(!s.online.value_or(false))continue;
  // Source ID prevents ambiguous limits when several providers are online.
  const auto prefix=active>1?s.id+": ":std::string{};
  if(s.maxVoltageVolts)add("Max Voltage",prefix+fixed(*s.maxVoltageVolts,2)+" V");
  if(s.maxCurrentAmps)add("Max Current",prefix+(*s.maxCurrentAmps>=1?fixed(*s.maxCurrentAmps,2)+" A":current(*s.maxCurrentAmps,false)));
 }
 if(source.empty()&&info.sources.empty())add("Power supplies",tr("Not detected"));
 return rows;
}
