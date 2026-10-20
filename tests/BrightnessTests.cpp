#include "platform/BrightnessService.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>
namespace fs=std::filesystem;
static void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
static void put(const fs::path& p,const std::string& value){std::ofstream(p)<<value<<'\n';}
static std::string get(const fs::path& p){std::ifstream input(p);std::string value;input>>value;return value;}
int main(){
 const auto root=fs::temp_directory_path()/("retrorun-brightness-test-"+std::to_string(getpid()));
 struct Cleanup{fs::path path;~Cleanup(){std::error_code error;fs::remove_all(path,error);}} cleanup{root};
 try {
  const auto panel=root/"panels/panel",state=root/"config/brightness";fs::create_directories(panel);
  put(panel/"max_brightness","255");put(panel/"brightness","128");
  BrightnessService service;service.initialize(root/"panels",state);
  require(service.supported() && service.percent()==50,"Backlight detection/scaling wrong");
  require(service.setPercent(5)==5 && get(panel/"brightness")=="13" && get(state)=="5","Low setting must remain visible and persist");
  require(service.setPercent(100)==100 && get(panel/"brightness")=="255","Upper limit wrong");
  put(panel/"brightness","64");require(service.percent()==25,"Hardware hotkey changes must remain visible");
  service.initialize(root/"panels",state);require(get(panel/"brightness")=="64","GUI return must not reapply saved brightness");
  for(int value:{-1,0,4,101}){bool rejected=false;try{service.setPercent(value);}catch(const std::exception&){rejected=true;}require(rejected && get(panel/"brightness")=="64","Invalid setting changed hardware");}
  fs::remove(state);fs::create_directory(state);bool failed=false;
  try{service.setPercent(80);}catch(const std::exception&){failed=true;}
  require(failed && get(panel/"brightness")=="64" && fs::is_directory(state),"Persistence failure must roll back hardware");
  for(const auto& e:fs::directory_iterator(state.parent_path()))require(e.path()==state,"Temporary setting leaked");
  for(const char* invalid:{"0","-1","garbage","1000001","255 junk"}){
   put(panel/"max_brightness",invalid);service.initialize(root/"panels");require(!service.supported(),"Invalid panel range accepted");
  }
  put(panel/"max_brightness","1");put(panel/"brightness","1");service.initialize(root/"panels");
  require(service.setPercent(5)==100 && get(panel/"brightness")=="1","Coarse panel must not turn black");
  fs::remove(panel/"brightness");failed=false;try{service.percent();}catch(const std::exception&){failed=true;}
  require(failed,"Disconnected panel must report an error");
  service.initialize(root/"missing");require(!service.supported(),"Unsupported backend advertised control");
  std::cout<<"Brightness scaling, limits, persistence, rollback, external changes and unavailable panels passed\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
