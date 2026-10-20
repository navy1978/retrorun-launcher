#include "platform/TimeService.h"
#include "model/DateTimeOptions.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>
namespace fs=std::filesystem;
void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
void put(const fs::path& path,const std::string& text){fs::create_directories(path.parent_path());std::ofstream(path)<<text;}
std::string get(const fs::path& path){std::ifstream file(path);return {std::istreambuf_iterator<char>(file),{}};}
int main(){
    const auto root=fs::temp_directory_path()/("retrorun-time-"+std::to_string(getpid()));
    fs::create_directories(root);struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{root};
    try{
        const auto zones=root/"zoneinfo",cache=root/"storage/timezone",runtime=root/"run/localtime";
        for(const char* zone:{"UTC","Europe/Brussels","America/New_York"})put(zones/zone,"TZif fixture: rules are owned by IANA/libc");
        put(root/"outside","TZif outside");fs::create_symlink(root/"outside",zones/"Escape");
        put(zones/"zone1970.tab","# IANA fixture\nBE +50+004 Europe/Brussels\nUS +40-074 America/New_York\nXX +00+000 ../outside\nXX +00+000 Escape\nXX +00+000 Europe/Brussels\n");
        fs::create_directories(runtime.parent_path());fs::create_symlink(zones/"UTC",runtime);
        TimeService service({zones,cache,runtime,true,false});
        require(service.zones()==std::vector<std::string>({"America/New_York","Europe/Brussels","UTC"}),"Timezone list must use valid bounded IANA entries, deduplicate and reject escapes");
        require(service.timezone()=="UTC","Fresh runtime timezone not detected");
        service.setTimezone("Europe/Brussels");require(get(cache)=="TIMEZONE=Europe/Brussels\n" && fs::read_symlink(runtime)==zones/"Europe/Brussels","Timezone was not persisted/applied using existing OS paths");
        TimeService reopened({zones,cache,runtime,true,false});require(reopened.timezone()=="Europe/Brussels","Timezone persistence not reloaded");
        for(const char* bad:{"../outside","Europe/../../outside","Europe/Brussels\nTIMEZONE=UTC","Escape","Europe/Unknown"}){
            bool rejected=false;try{service.setTimezone(bad);}catch(...){rejected=true;}
            require(rejected && get(cache)=="TIMEZONE=Europe/Brussels\n","Invalid timezone modified configuration");
        }
        const auto bad=root/"run/directory";fs::create_directory(bad);
        TimeService cannotApply({zones,cache,bad,true,false});bool failed=false;try{cannotApply.setTimezone("UTC");}catch(...){failed=true;}
        require(failed && get(cache)=="TIMEZONE=Europe/Brussels\n" && fs::is_directory(bad),"Failed live timezone apply did not roll back persisted choice");
        TimeService stub({zones,cache,runtime,false,false});require(stub.zones().empty(),"Unsupported backend exposes controls");
        failed=false;try{stub.setTimezone("UTC");}catch(...){failed=true;}require(failed,"Unsupported backend changed host timezone");
        std::tm value{};value.tm_year=124;value.tm_mon=10;value.tm_mday=20;value.tm_hour=13;value.tm_min=5;
        require(displayDate(value,DateFormat::YearMonthDay)=="2024-11-20" && displayDate(value,DateFormat::DayMonthYear)=="20/11/2024" && displayDate(value,DateFormat::MonthDayYear)=="11/20/2024","Date presentation order incorrect");
        require(displayTime(value,true)=="13:05" && displayTime(value,false)=="01:05 PM","Clock formatting incorrect");
        value.tm_hour=0;require(displayTime(value,false)=="12:05 AM","Midnight must display as 12 AM");
        value.tm_hour=12;require(displayTime(value,false)=="12:05 PM","Noon must display as 12 PM");
        std::cout<<"IANA list validation, OS persistence, rollback, portable capabilities and date/time formats passed\n";
    }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
