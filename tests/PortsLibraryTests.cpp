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
  const auto request=ports::prepare(root,games[1].path);require(request.arguments==std::vector<std::string>{"/bin/bash",std::filesystem::canonical(root/"B port.sh").string()},"Native argv quoting changed");require(request.workingDirectory==root,"Port cwd incorrect");
  bool rejected=false;try{ports::prepare(root,root/"outside.sh");}catch(...){rejected=true;}require(rejected,"External script accepted");
  require(ports::scan(root/"absent").empty(),"Absent library should be empty");
  std::cout<<"Ports library PASS\n";
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
