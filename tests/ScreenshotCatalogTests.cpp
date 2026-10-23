#include "library/ScreenshotCatalog.h"
#include "launch/StateIdentity.h"
#include "config/RetroRunMedia.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <sys/stat.h>
#include <unistd.h>
namespace fs=std::filesystem;
static void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
static void put(const fs::path& path,const std::string& text){std::ofstream(path)<<text;}
int main(){
 const auto root=fs::temp_directory_path()/("retrorun-gallery-catalog-"+std::to_string(getpid()));
 struct Cleanup{fs::path path;~Cleanup(){std::error_code error;fs::remove_all(path,error);}} cleanup{root};
 try {
  fs::create_directories(root/"shots #1");fs::create_directories(root/"working/relative");
  const auto config=root/"runtime.cfg";
  System system;system.retroRun=RetroRunConfig{};system.retroRun->config=config.string();system.retroRun->workingDirectory=(root/"working").string();
  put(config,"\xef\xbb\xbf# test\nretrorun_screenshot_folder = relative # comment\n");
  auto roots=screenshotDirectories({system,system},root);
  require(roots.size()==1 && roots[0]==fs::canonical(root/"working/relative"),"Relative screenshot root must follow runtime cwd and deduplicate profiles");
  put(config,"retrorun_screenshot_folder = \""+(root/"shots #1").string()+"\" ; comment\nretrorun_screenshot_folder = 'unterminated\n");
  roots=screenshotDirectories({system},root);require(roots.size()==1 && roots[0]==root/"shots #1","Quoted path or invalid duplicate differs from runtime behavior");
  fs::create_directory_symlink(root/"shots #1",root/"alias");
  put(root/"shots #1/new.PNG","test");put(root/"shots #1/old.png","test");put(root/"shots #1/ignore.txt","test");put(root/"shots #1/.hidden.png","test");
  fs::create_directories(root/"shots #1/nested");put(root/"shots #1/nested/skip.png","test");
  fs::create_symlink(root/"shots #1/new.PNG",root/"shots #1/link.png");
  require(mkfifo((root/"shots #1/pipe.png").c_str(),0600)==0,"FIFO fixture failed");
  fs::last_write_time(root/"shots #1/old.png",fs::file_time_type::clock::now()-std::chrono::hours(1));
  auto catalog=ScreenshotCatalog::scan({roots[0],root/"alias"});
  require(catalog.entries.size()==2 && catalog.entries.front().path.filename()=="new.PNG","Ordering, root dedup, symlink/FIFO/hidden/nested filtering wrong");
  require(catalog.entries[0].gamePath.empty(),"Legacy filename invented a game association");
  require(rr::state_identity::write(root/"shots #1/new.PNG",{{"kind","screenshot"},{"bytes","4"},{"romPath","/roms/gb/Actual game.gb"}}),"Screenshot metadata fixture failed");
  catalog=ScreenshotCatalog::scan(roots);
  require(catalog.entries[0].gamePath=="/roms/gb/Actual game.gb" && catalog.entries[0].gameLabel=="Actual game","Runtime association not loaded");
  require(rr::state_identity::write(root/"shots #1/new.PNG",{{"kind","screenshot"},{"bytes","99"},{"romPath","/roms/gb/Wrong.gb"}}),"Invalid metadata fixture failed");
  catalog=ScreenshotCatalog::scan(roots);require(catalog.entries[0].gamePath.empty(),"Stale screenshot association accepted");
  for(unsigned i=0;i<ScreenshotCatalog::capacity+8;++i)put(root/"shots #1"/("test"+std::to_string(i)+".png"),"test");
  catalog=ScreenshotCatalog::scan(roots);require(catalog.entries.size()==ScreenshotCatalog::capacity && catalog.limited,"Gallery must remain bounded");
  require(ScreenshotCatalog::scan({root/"missing"}).unavailable,"Missing root must report unavailable");
  put(config,"retrorun_screenshot_folder =\n");require(screenshotDirectories({system},root).empty(),"Empty setting must not browse filesystem root");
  fs::remove(config);require(mkfifo(config.c_str(),0600)==0,"Config FIFO fixture failed");
  require(screenshotDirectories({system},root).empty(),"Config FIFO must not block root discovery");
  std::cout<<"Verified runtime path parsing, bounded gallery ordering and filesystem filtering passed\n";
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
