#include "library/RecentCollection.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>
namespace fs=std::filesystem;
static void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
static void put(const fs::path& path,const std::string& text){std::ofstream(path)<<text;}
int main(){
 const auto root=fs::temp_directory_path()/("retrorun-recent-test-"+std::to_string(getpid()));
 struct Cleanup{fs::path root;~Cleanup(){std::error_code error;fs::remove_all(root,error);}} cleanup{root};
 try {
  fs::create_directories(root/"gb");fs::create_directories(root/"nes");const auto file=root/"activity.xml";
  require(RecentGames::load(file).empty(),"Missing history must be empty");
  auto commit=[&](const std::string& system,const std::string& rom,std::uint64_t when){const auto pending=RecentGames::stage(file,system,rom,when);fs::rename(pending,file);};
  const auto first=(root/"gb/A & 'quoted'.gb").string(),second=(root/"nes/B.nes").string();
  auto pending=RecentGames::stage(file,"gb",first,100);
  require(RecentGames::load(file).empty() && RecentGames::load(pending).size()==1,"Staging must not publish an unstarted launch");fs::rename(pending,file);
  commit("nes",second,200);commit("gb",first,90);
  auto entries=RecentGames::load(file);
  require(entries.size()==2 && entries[0].system=="gb" && entries[0].path==first && entries[0].count==2 && entries[0].launched==90,"MRU identity/count/clock rollback/literal path broken");
  require(RecentGames::complete(file,"gb",first,90,125,"clean"),"Completion failed");
  entries=RecentGames::load(file);
  require(entries[0].lastSessionSeconds==125 && entries[0].totalSessionSeconds==125,"Measured duration lost");
  require(!RecentGames::complete(file,"gb",first,90,125,"clean"),"Duplicate duration added twice");
  commit("gb",first,300);
  require(!RecentGames::load(file)[0].lastSessionSeconds,"Uncompleted session must not claim an old duration");
  require(!RecentGames::complete(file,"gb",first,90,5,"clean"),"Old completion modified new launch");
  require(RecentGames::complete(file,"gb",first,300,0,"crash"),"Zero-duration crash must be representable");
  entries=RecentGames::load(file);require(entries[0].totalSessionSeconds==125 && entries[0].lastSessionSeconds==0,"Cumulative time or zero value broken");
  put(first,"fake");put(second,"fake");
  put(root/"gb/gamelist.xml","<gameList><game><path>./A &amp; 'quoted'.gb</path><name>Game A</name><developer>Test Dev</developer></game></gameList>");
  System gb;gb.name="gb";gb.path=(root/"gb").string();gb.extensions={".gb"};
  System nes;nes.name="nes";nes.path=(root/"nes").string();nes.extensions={".nes"};
  GameLibrary library;library.setCacheDirectory(root/"cache");
  auto games=collectRecentGames(entries,library,{gb,nes},root);
  require(games.size()==2 && games[0].first=="gb" && games[0].second.developer=="Test Dev" && games[1].first=="nes","Recent collection lost order or shared metadata");
  collectRecentGames(entries,library,{gb,nes},root);require(std::string(library.lastLoadSource())=="memory cache","History must reuse library snapshots");
  fs::remove(second);games=collectRecentGames(entries,library,{gb,nes},root);require(games.size()==1,"Removed ROM must not remain launchable in history");
  require(collectRecentGames(entries,library,{},root).empty(),"Removed system must not remain launchable");
  for(unsigned i=0;i<40;++i)commit("gb",(root/("fake"+std::to_string(i)+".gb")).string(),i+1);
  entries=RecentGames::load(file);require(entries.size()==RecentGames::limit && entries.front().path.find("fake39.gb")!=std::string::npos,"History bound/MRU eviction failed");
  const auto before=fs::file_size(file);bool failed=false;try{RecentGames::stage(file,"","invalid",1);}catch(const std::exception&){failed=true;}require(failed && fs::file_size(file)==before,"Invalid launch damaged history");
  put(file,"<activity version='1'><game system='gb' path='a' launched='1junk' count='1'/></activity>");
  failed=false;try{RecentGames::load(file);}catch(const std::exception&){failed=true;}require(failed,"Invalid timestamp accepted");
  put(file,"<activity version='1'><game system='gb' path='a' launched='1' count='1'/><game system='gb' path='a' launched='2' count='2'/></activity>");
  failed=false;try{RecentGames::load(file);}catch(const std::exception&){failed=true;}require(failed,"Duplicate history identity accepted");
  put(file,std::string(256*1024+1,'x'));failed=false;try{RecentGames::load(file);}catch(const std::exception&){failed=true;}require(failed,"Oversized history accepted");
  std::cout<<"Atomic activity staging, bounded MRU/count, shared metadata/cache, missing ROMs and malformed history passed\n";
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
