#include "platform/DisplaySleep.h"
#include "app/IdleTimer.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>
namespace fs=std::filesystem;
static void require(bool b,const char* text){if(!b)throw std::runtime_error(text);}
static void put(const fs::path& p,unsigned n){std::ofstream(p)<<n<<'\n';}
static unsigned get(const fs::path& p){std::ifstream f(p);unsigned n=999;f>>n;return n;}
int main(){
 const auto root=fs::temp_directory_path()/("retrorun-display-test-"+std::to_string(getpid()));
 struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{root};
 try {
  fs::create_directories(root/"panel");const auto power=root/"panel/bl_power",brightness=root/"panel/brightness";
  put(power,0);put(brightness,51);
  DisplaySleep display;display.initialize(root);require(display.supported(),"Test backlight unavailable");
  require(display.suspend() && get(power)==4,"Backlight did not enter powerdown");
  put(brightness,35);require(display.resume() && get(power)==0 && get(brightness)==51,"Wake must restore brightness and power");
  require(display.resume(),"Wake cleanup must be idempotent");
  put(power,4);require(display.recover() && get(power)==0,"Startup must recover after a sleeping process crash");
  require(display.suspend(),"Second suspend failed");fs::remove(power);
  require(!display.resume(),"Failed wake must report failure");put(power,4);
  require(display.resume() && get(power)==0,"Failed wake must remain retryable");
  display.initialize(root/"unavailable");require(!display.supported() && !display.suspend(),"Unsupported backends must not pretend to power off");
  IdleTimer idle;idle.reset(101);require(!idle.due(100,1),"Future activity triggered sleep");idle.reset(0xfffffff0u);require(idle.due(60000,1),"Tick wrap broke sleep");idle.reset(100);require(!idle.due(1000000,0),"Off must disable idle timeout");
  require(!idle.due(60099,1) && idle.due(60100,1),"One-minute timeout boundary wrong");
  idle.reset(0xfffffff0u);require(idle.due(59984,1),"Timeout failed across tick wrap");
  idle.reset(70000);require(!idle.due(70000,3),"Activity must reset idle timeout");
  std::cout<<"Display sleep, restore, crash recovery and idle deadlines passed\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
