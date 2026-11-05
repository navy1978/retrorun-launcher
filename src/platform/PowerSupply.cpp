#include "PowerSupply.h"
#include <algorithm>
#include <charconv>
#include <chrono>
#include <cstring>
#include <cerrno>
#include <sys/stat.h>
#include <fcntl.h>
#include <string_view>
#include <unistd.h>

namespace {
enum P {Type,Scope,Present,Capacity,Status,Health,Voltage,Current,Power,ChargeFull,ChargeNow,
 EnergyFull,EnergyNow,Temp,Cycles,EmptyNow,EmptyAvg,Empty,FullNow,FullAvg,Full,Online,VoltageMax,CurrentMax,UsbType,Counter,Name,Count};
constexpr const char* names[]={"type","scope","present","capacity","status","health","voltage_now","current_now","power_now","charge_full","charge_now","energy_full","energy_now","temp","cycle_count","time_to_empty_now","time_to_empty_avg","time_to_empty","time_to_full_now","time_to_full_avg","time_to_full","online","voltage_max","current_max","usb_type","charge_counter","name"};
std::size_t file(const std::filesystem::path& path,char* out,std::size_t size){
 int fd=open(path.c_str(),O_RDONLY|O_CLOEXEC|O_NONBLOCK);if(fd<0)return 0;
 struct stat st{};if(fstat(fd,&st)!=0||!S_ISREG(st.st_mode)){close(fd);return 0;}
 ssize_t n=-1;for(unsigned attempt=0;attempt<3;++attempt){n=::read(fd,out,size);if(n>=0||errno!=EINTR)break;}
 close(fd);return n>0 && std::size_t(n)<size?std::size_t(n):0;
}
std::string_view trim(std::string_view v){while(!v.empty()&&(v.front()==' '||v.front()=='\t'||v.front()=='\r'||v.front()=='\n'))v.remove_prefix(1);while(!v.empty()&&(v.back()==' '||v.back()=='\t'||v.back()=='\r'||v.back()=='\n'||v.back()=='\0'))v.remove_suffix(1);return v;}
std::optional<std::int64_t> number(std::string_view v){v=trim(v);std::int64_t n=0;if(v.empty())return {};auto parsed=std::from_chars(v.data(),v.data()+v.size(),n);if(parsed.ec!=std::errc{}||parsed.ptr!=v.data()+v.size())return {};return n;}
bool eq(std::string_view a,std::string_view b){if(a.size()!=b.size())return false;for(std::size_t i=0;i<a.size();++i){auto c=a[i];if(c>='A'&&c<='Z')c+=32;if(c!=b[i])return false;}return true;}
std::string text(std::string_view v){v=trim(v);if(v.size()>96)return {};for(unsigned char c:v)if(c<32||c==127)return {};return std::string(v);}
std::optional<double> scaled(std::optional<std::int64_t> n,double divisor,double low,double high){if(!n)return {};const double v=double(*n)/divisor;return v>=low&&v<=high?std::optional<double>(v):std::nullopt;}
}
struct PowerSupplyReader::Properties {
 std::array<std::array<char,128>,Count> storage{};
 std::array<std::string_view,Count> values{};
 std::array<bool,Count> provided{};
 // Views always point into storage, even across a return-value move/copy.
 Properties()=default;
 Properties(const Properties& other):storage(other.storage),provided(other.provided){for(unsigned i=0;i<Count;++i)values[i]={storage[i].data(),other.values[i].size()};}
 void put(unsigned i,std::string_view value){value=trim(value);provided[i]=true;if(value.size()>=storage[i].size())return;std::memcpy(storage[i].data(),value.data(),value.size());values[i]={storage[i].data(),value.size()};}
 std::optional<std::int64_t> integer(unsigned i)const{return number(values[i]);}
};
PowerSupplyReader::PowerSupplyReader(std::filesystem::path root):root_(std::move(root)){
#ifdef __linux__
 if(root_.empty())root_="/sys/class/power_supply";
#endif
}
PowerSupplyReader::Properties PowerSupplyReader::read(const Supply& supply,bool detailed){
 static_assert(Count==propertyCount,"property table mismatch");
 Properties out;
 auto wanted=[&](unsigned i){return detailed||i==Present||i==Capacity||i==Status||i==Online;};
 bool needUevent=supply.inspectUevent;
 for(unsigned i=0;i<Count;++i)if(wanted(i)&&i!=Type&&i!=Scope&&i!=Name&&i!=UsbType&&i!=Counter&&supply.provided[i]&&supply.paths[i].empty())needUevent=true;
 if(supply.hasUevent&&needUevent){
  char buffer[8192];const auto length=file(supply.uevent,buffer,sizeof buffer);std::string_view input(buffer,length);
  while(!input.empty()){
   const auto newline=input.find('\n');const auto line=input.substr(0,newline);const auto equal=line.find('=');
   if(equal!=std::string_view::npos && line.substr(0,13)=="POWER_SUPPLY_"){
    const auto key=line.substr(13,equal-13);
    for(unsigned i=0;i<Count;++i)if(eq(key,names[i])){out.put(i,line.substr(equal+1));break;}
   }
   if(newline==std::string_view::npos)break;
   input.remove_prefix(newline+1);
  }
 }
 for(unsigned i=0;i<Count;++i){
  if(!wanted(i))continue;
  if(!supply.inspectUevent&&(i==Type||i==Scope||i==Name||i==UsbType||i==Counter))continue;
  if(supply.paths[i].empty())continue;
  char value[128];const auto n=file(supply.paths[i],value,sizeof value);
  // Prefer direct properties; a failed read must not reuse stale uevent data.
  out.values[i]={};out.provided[i]=true;if(n)out.put(i,{value,n});
 }
 return out;
}
PowerSupplyReader::Supply PowerSupplyReader::describe(const std::filesystem::path& directory){
 Supply s;s.directory=directory;s.id=directory.filename().string();s.uevent=directory/"uevent";
 std::error_code error;s.hasUevent=std::filesystem::exists(s.uevent,error);
 for(unsigned i=0;i<Count;++i){auto path=directory/names[i];error.clear();if(std::filesystem::exists(path,error))s.paths[i]=std::move(path);}
 const auto p=read(s,true);s.inspectUevent=false;s.provided=p.provided;s.type=text(p.values[Type]);s.scope=text(p.values[Scope]);
 if(eq(s.type,"battery"))s.kind=PowerSupplyKind::Battery;
 else if(eq(s.type,"mains")||eq(s.type,"ac"))s.kind=PowerSupplyKind::AC;
 else if(s.type.size()>=3 && eq(std::string_view(s.type).substr(0,3),"usb"))s.kind=PowerSupplyKind::USB;
 else if(s.type.empty()){
  if(p.provided[Capacity]||p.provided[ChargeFull]||p.provided[EnergyFull]||p.provided[ChargeNow]||p.provided[EnergyNow]||eq(p.values[Status],"discharging"))s.kind=PowerSupplyKind::Battery;
  else if(p.provided[Online]){
   // Older drivers omit type. Names are only a secondary hint when the
   // source also exposes online + electrical limit capabilities.
   const auto id=p.values[Name].empty()?std::string_view(s.id):p.values[Name];
   if(p.provided[UsbType])s.kind=PowerSupplyKind::USB;
   else if(p.provided[VoltageMax]&&p.provided[CurrentMax]){
    if(eq(id,"usb"))s.kind=PowerSupplyKind::USB;
    else if(eq(id,"ac")||eq(id,"mains"))s.kind=PowerSupplyKind::AC;
   }
  }
 }
 return s;
}
void PowerSupplyReader::discover(std::uint32_t now){
 batteries_.clear();sources_.clear();discovered_=true;discoveredAt_=now;if(root_.empty())return;
 auto add=[&](const std::filesystem::path& path){auto s=describe(path);if(s.kind==PowerSupplyKind::Battery)batteries_.push_back(std::move(s));else if(s.provided[Online]||s.kind==PowerSupplyKind::AC||s.kind==PowerSupplyKind::USB)sources_.push_back(std::move(s));};
 // Preserve the existing direct-battery fixture API used by warning tests.
 std::error_code error;
 if(std::filesystem::exists(root_/"capacity",error)||std::filesystem::exists(root_/"status",error))add(root_);
 else {
  std::filesystem::directory_iterator it(root_,error),end;
  unsigned count=0;for(;!error&&it!=end&&count<64;it.increment(error),++count){std::error_code e;if(it->is_directory(e))add(it->path());}
 }
 auto less=[](const Supply& a,const Supply& b){auto rank=[](const Supply& s){return eq(s.scope,"system")?0:eq(s.scope,"device")?2:1;};if(rank(a)!=rank(b))return rank(a)<rank(b);if(a.provided[Capacity]!=b.provided[Capacity])return a.provided[Capacity];return a.id<b.id;};
 std::sort(batteries_.begin(),batteries_.end(),less);
 std::sort(sources_.begin(),sources_.end(),[](const Supply& a,const Supply& b){return a.id<b.id;});
 information_.sources.resize(sources_.size());
}
const PowerInformation& PowerSupplyReader::sample(std::uint32_t now,bool detailed){
 if(!discovered_ || now-discoveredAt_>=30000u)discover(now);
 information_.batteryDetected=false;information_.battery={};information_.acOnline.reset();information_.usbOnline.reset();information_.externalOnline=false;
 for(const auto& s:batteries_){
  const auto p=read(s,detailed);const auto present=p.integer(Present);
  std::error_code existsError;
  if((present&&*present==0)||!std::filesystem::exists(s.directory,existsError))continue;
  information_.batteryDetected=true;auto& b=information_.battery;b.id=s.id;b.status=text(p.values[Status]);b.health=detailed?text(p.values[Health]):std::string{};
  auto& c=b.capabilities;const auto& cap=s.provided;
  c.capacity=cap[Capacity];c.status=cap[Status];c.health=cap[Health];c.voltageNow=cap[Voltage];c.currentNow=cap[Current];c.powerNow=cap[Power];c.chargeFull=cap[ChargeFull];c.chargeNow=cap[ChargeNow];c.energyFull=cap[EnergyFull];c.energyNow=cap[EnergyNow];c.temperature=cap[Temp];c.cycleCount=cap[Cycles];c.timeToEmpty=cap[Empty]||cap[EmptyNow]||cap[EmptyAvg];c.timeToFull=cap[Full]||cap[FullNow]||cap[FullAvg];
  if(auto n=p.integer(Capacity);n&&*n>=0&&*n<=100)b.capacityPercent=int(*n);
  if(!detailed)break;
  b.voltageVolts=scaled(p.integer(Voltage),1e6,.1,1000);b.currentAmps=scaled(p.integer(Current),1e6,-1000,1000);
  if(b.voltageVolts&&b.currentAmps)b.powerWatts=*b.voltageVolts * *b.currentAmps;
  else {b.powerWatts=scaled(p.integer(Power),1e6,-1e6,1e6);if(b.powerWatts&&*b.powerWatts>0&&b.status=="Discharging")b.powerWatts=-*b.powerWatts;}
  b.fullCapacityMah=scaled(p.integer(ChargeFull),1000,.001,1e9);b.remainingCapacityMah=scaled(p.integer(ChargeNow),1000,0,1e9);
  b.energyFullWh=scaled(p.integer(EnergyFull),1e6,.000001,1e9);b.energyNowWh=scaled(p.integer(EnergyNow),1e6,0,1e9);
  if(b.remainingCapacityMah&&b.fullCapacityMah&&*b.remainingCapacityMah>*b.fullCapacityMah*1.2)b.remainingCapacityMah.reset();
  if(b.energyNowWh&&b.energyFullWh&&*b.energyNowWh>*b.energyFullWh*1.2)b.energyNowWh.reset();
  b.temperatureCelsius=scaled(p.integer(Temp),10,-100,200);
  if(auto n=p.integer(Cycles);n&&*n>=0&&*n<=10000000)b.cycleCount=unsigned(*n);
  for(auto i:{EmptyAvg,EmptyNow,Empty})if(!b.timeToEmptySeconds)b.timeToEmptySeconds=scaled(p.integer(i),1,1,30*24*3600);
  for(auto i:{FullAvg,FullNow,Full})if(!b.timeToFullSeconds)b.timeToFullSeconds=scaled(p.integer(i),1,1,30*24*3600);
  // charge_counter is intentionally never a remaining-charge source.
  break;
 }
 bool unknownAc=false,unknownUsb=false;
 for(std::size_t i=0;i<sources_.size();++i){
  const auto& s=sources_[i];const auto p=read(s,detailed);auto& v=information_.sources[i];v={};v.id=s.id;v.type=s.type;v.kind=s.kind;
  if(auto n=p.integer(Online);n&&(*n==0||*n==1))v.online=bool(*n);
  if(v.online&&*v.online)information_.externalOnline=true;
  auto merge=[&](std::optional<bool>& result){if(v.online)result=result.value_or(false)||*v.online;};
  if(s.kind==PowerSupplyKind::AC){merge(information_.acOnline);unknownAc=unknownAc||!v.online;}
  if(s.kind==PowerSupplyKind::USB){merge(information_.usbOnline);unknownUsb=unknownUsb||!v.online;}
  if(!detailed)continue;
  const auto volts=p.integer(VoltageMax),amps=p.integer(CurrentMax);
  // Isolated compatibility rule for old USB limit attributes: a millivolt-
  // sized voltage_max enables milliamp scaling of current_max as a pair.
  const bool legacy=s.kind==PowerSupplyKind::USB&&volts&&*volts>=1000&&*volts<=60000;
  v.normalizedLegacyLimits=legacy;
  v.maxVoltageVolts=scaled(volts,legacy?1000:1e6,.1,1000);
  v.maxCurrentAmps=scaled(amps,legacy&&amps&&*amps>0&&*amps<=20000?1000:1e6,.000001,1000);
 }
 if(unknownAc&&!information_.acOnline.value_or(false))information_.acOnline.reset();
 if(unknownUsb&&!information_.usbOnline.value_or(false))information_.usbOnline.reset();
 return information_;
}

PowerSupplyReader& defaultPowerSupplyReader(){static PowerSupplyReader reader;return reader;}
const PowerInformation& PowerSupplyReader::sampleNow(bool detailed){
 const auto now=std::uint32_t(std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count());
 return sample(now,detailed);
}
