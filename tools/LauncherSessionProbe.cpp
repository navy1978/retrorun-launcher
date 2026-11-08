// Deployment smoke check: exercise the loaded shared backend without starting a
// core, touching user selection state, or opening SDL/DRM. Use a scratch state path.
#include "launch/LauncherSession.h"
#include <iostream>
#include <stdexcept>
#include <algorithm>
int main(int argc,char** argv){
 try{
  if(argc!=3)throw std::runtime_error("Usage: launcher-session-probe es_systems.cfg scratch-state");
  LauncherSession session(argv[0],argv[1],argv[2]);
  LaunchRequest request;request.arguments={"/bin/true"};
  for(const auto* section:{"demoscene","free-games","systems","favorites","activity"}){
   LauncherSelection selection;selection.section=section;selection.system="demoscene";selection.rom="probe-only";
   session.saveSelection(selection);auto restored=LauncherSession::readSelection(argv[2],argv[1]);
   if(!restored || restored->section!=section)throw std::runtime_error("Session checkpoint did not round-trip");
   const auto prepared=session.prepare(request,selection.system,selection.rom,selection.section);
   if(std::string(section)!="systems" && std::find(prepared.begin(),prepared.end(),section)==prepared.end())throw std::runtime_error("Resume section missing from prepared launch");
   session.prepareRestart(selection.system,selection.rom,selection.section);
  }
  std::cout<<"Loaded backend supports Demo Scene and existing launch/resume checkpoints; no emulator executed\n";return 0;
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
