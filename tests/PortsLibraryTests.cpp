#include "library/PortsLibrary.h"
#include <fstream>
#include <iostream>
#include <unistd.h>
static void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
int main(){
 const auto root=std::filesystem::temp_directory_path()/("ports fixture ' $()-"+std::to_string(getpid()));std::filesystem::create_directories(root/"data");
 struct Cleanup{std::filesystem::path root;~Cleanup(){std::filesystem::remove_all(root);}} cleanup{root};
 try{
  for(const auto* name:{"B port.sh","alpha.sh","PortMaster.sh",".hidden.sh","ignored.txt"})std::ofstream(root/name)<<"exit 0\n";
  std::ofstream(root/"data/nested.sh")<<"exit 0\n";
  std::filesystem::create_symlink("/bin/sh",root/"outside.sh");
  std::ofstream(root/"gamelist.xml")<<"<gameList><game><path>./alpha.sh</path><name>A title</name><image>./cover.png</image><desc>Port description</desc></game></gameList>";
  const auto games=ports::scan(root);require(games.size()==2,"Scan included manager, hidden, nested or external scripts");
  require(games[0].name=="A title" && games[0].description=="Port description" && games[0].image==(root/"cover.png").string(),"Shared metadata lost");
  // Manual installs need no root gamelist: find their own logo without
  // recursively taking cover images belonging to another game catalog.
  std::filesystem::create_directories(root/"b-port/assets/covers");
  std::ofstream(root/"b-port/assets/logo.png")<<"owned logo fixture";
  std::ofstream(root/"b-port/assets/covers/cover.png")<<"unrelated cover fixture";
  std::filesystem::create_directories(root/"different-folder");
  std::ofstream(root/"different-folder/screenshot.jpg")<<"owned screenshot fixture";
  std::ofstream(root/"different-folder/gameinfo.xml")<<"<gameList><game><path>./alpha.sh</path><name>Local title</name><image>./different-folder/screenshot.jpg</image></game></gameList>";
  const auto local=ports::scan(root);
  require(local[0].name=="A title" && local[0].image==(root/"different-folder/screenshot.jpg").string(),"PortMaster gameinfo root-relative artwork was lost or overwrote user title");
  require(local[1].image==(root/"b-port/assets/logo.png").string() && local[1].artworkOrigin==ArtworkOrigin::Original,"Manual folder logo must precede generated artwork");
  std::filesystem::remove(root/"b-port/assets/logo.png");
  require(ports::scan(root)[1].image.empty(),"Do not use another game's nested catalog cover as the port logo");
  std::ofstream(root/"cover.png")<<"user artwork fixture";
  require(ports::scan(root)[0].image==(root/"cover.png").string(),"Valid user artwork must keep priority over bundled metadata");
  std::ofstream(root/"gamelist.xml")<<"<gameList><game><path>./alpha.sh</path><image>./cover.png</image><retrorunScrape cover=\"generated\"/></game></gameList>";
  const auto generated=ports::scan(root);
  const auto restored=std::find_if(generated.begin(),generated.end(),[](const auto& game){return game.relativePath=="alpha.sh";});
  require(restored!=generated.end() && restored->image==(root/"different-folder/screenshot.jpg").string(),"Bundled artwork must replace an older generated cover");
  const auto request=ports::prepare(root,games[1].path);require(request.arguments==std::vector<std::string>{"/bin/bash",std::filesystem::canonical(root/"B port.sh").string()},"Native argv quoting changed");require(request.workingDirectory==root,"Port cwd incorrect");
  bool rejected=false;try{ports::prepare(root,root/"outside.sh");}catch(...){rejected=true;}require(rejected,"External script accepted");
  require(ports::scan(root/"absent").empty(),"Absent library should be empty");
  std::cout<<"Ports library PASS\n";
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
