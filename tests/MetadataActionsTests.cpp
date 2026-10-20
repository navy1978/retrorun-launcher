#include "scrape/LibretroScraper.h"
#include <pugixml.hpp>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>
namespace fs=std::filesystem;
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
void put(const fs::path& p,const std::string& text){fs::create_directories(p.parent_path());std::ofstream(p,std::ios::binary).write(text.data(),text.size());}
std::string text(const std::string& value){return std::string(1,char(0xd9))+char(value.size())+value;}
std::string database(){
 std::string data(1,char(0x82));data+=text("name")+text("Canonical Fixture")+text("sha1")+text("a9993e364706816aba3e25717850c26c9cd0d89d");data+=char(0xc0);std::string out("RARCHDB\0",8);for(int i=7;i>=0;--i)out+=char((std::uint64_t(16+data.size())>>(8*i))&255);return out+data+std::string("\x81\xa5" "count\x01",8);
}
int main(){
 const auto root=fs::temp_directory_path()/("retrorun-metadata-actions-"+std::to_string(getpid()));struct Cleanup{fs::path path;~Cleanup(){std::error_code e;fs::remove_all(path,e);}} cleanup{root};
 try{
  System system;system.name="gb";system.path="gb";system.extensions={".gb"};
  const auto dir=root/"gb",xml=dir/"gamelist.xml",a=dir/"a.gb",b=dir/"b.gb";
  put(a,"abc");put(b,"abc");put(root/"outside.gb","abc");
  const std::string initial="<gameList><game><path>./a.gb</path><name>Original A</name><desc>Story A</desc><favorite>true</favorite><playcount>17</playcount><lastplayed>20261020</lastplayed><custom>retain</custom></game><game><path>./b.gb</path><name>Original B</name><desc>Story B</desc><favorite>true</favorite><playcount>9</playcount><hidden>true</hidden></game></gameList>";
  put(xml,initial);const auto cache=root/"cache";put(cache/(std::string("Nintendo - Game Boy-")+LibretroDatabaseCommit+".rdb"),database());
  unsigned finalTotal=0;auto download=[&](const std::string&,const fs::path& p,std::size_t){std::string png("\x89PNG\r\n\x1a\n",8);png+=std::string("\0\0\0\x0dIHDR\0\0\0\x01\0\0\0\x01",16);put(p,png);return true;};
  const auto stats=scrapeLibretroSystem(system,root,cache,download,[&](unsigned,unsigned n){finalTotal=n;},{},ScrapeMode::All,a);
  require(stats.matched==1 && finalTotal==1,"Single-game scrape processed more than its target");
  pugi::xml_document doc;require(doc.load_file(xml.c_str()),"Invalid XML");auto first=doc.child("gameList").child("game"),second=first.next_sibling("game");
  require(std::string(first.child_value("name"))=="Canonical Fixture" && std::string(second.child_value("name"))=="Original B","Single-game scrape touched another game's metadata");
  const auto image=dir/fs::path(first.child_value("image"));
  auto result=clearGameMetadata(system,root,a);require(result.matched==1,"Single-game clear failed");
  require(doc.load_file(xml.c_str()),"Cleared XML invalid");first=doc.child("gameList").child("game");second=first.next_sibling("game");
  require(!first.child("name") && !first.child("desc") && !first.child("image") && !first.child("retrorunScrape"),"Descriptive metadata/provenance not cleared");
  require(std::string(first.child_value("favorite"))=="true" && std::string(first.child_value("playcount"))=="17" && std::string(first.child_value("lastplayed"))=="20261020" && std::string(first.child_value("custom"))=="retain","User favorites/statistics/custom data were lost");
  require(std::string(second.child_value("name"))=="Original B" && fs::exists(a) && fs::exists(b) && fs::exists(image),"Clear touched another game, ROM or artwork file");
  auto backups=dir/".retrorun-metadata-backups";require(fs::is_directory(backups) && fs::directory_iterator(backups)!=fs::directory_iterator{},"Clear did not retain a recoverable XML backup");
  result=clearGameMetadata(system,root);require(result.matched==1,"System clear did not clear remaining game");
  require(doc.load_file(xml.c_str()),"System clear XML invalid");second=doc.child("gameList").child("game").next_sibling("game");require(!second.child("name") && std::string(second.child_value("favorite"))=="true" && std::string(second.child_value("playcount"))=="9" && std::string(second.child_value("hidden"))=="true","System clear lost personal flags/statistics");
  const auto unchanged=fs::last_write_time(xml);require(clearGameMetadata(system,root).matched==0 && fs::last_write_time(xml)==unchanged,"Empty clear must not rewrite XML");
  bool rejected=false;try{clearGameMetadata(system,root,root/"outside.gb");}catch(...){rejected=true;}require(rejected,"Cross-system target accepted");
  put(xml,initial);bool cancelled=false;try{clearGameMetadata(system,root,{},[]{return true;});}catch(...){cancelled=true;}require(cancelled,"Clear cancellation ignored");
  require(doc.load_file(xml.c_str()) && std::string(doc.child("gameList").child("game").child_value("name"))=="Original A","Cancelled clear modified metadata");
  put(xml,"broken");rejected=false;try{clearGameMetadata(system,root);}catch(...){rejected=true;}require(rejected,"Invalid XML must not be overwritten");
  System psx;psx.name="psx";psx.path="psx";psx.extensions={".cue"};
  put(root/"psx/Disc/Game.cue","fixture");
  put(root/"psx/gamelist.xml","<gameList><game><path>./Disc/Game.cue</path><name>Nested</name><favorite>true</favorite></game></gameList>");
  require(clearGameMetadata(psx,root,root/"psx/Disc/Game.cue").matched==1,"Nested disc metadata target rejected");
  require(doc.load_file((root/"psx/gamelist.xml").c_str()) && !doc.child("gameList").child("game").child("name") && std::string(doc.child("gameList").child("game").child_value("favorite"))=="true","Nested clear lost flags");
  std::cout<<"Single-game scrape, confirmed-clear backend, backups, favorites/statistics and target isolation passed\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
