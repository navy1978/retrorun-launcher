#include "ScriptBundles.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>
#include <ctime>
namespace fs=std::filesystem;
void check(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
template<class F>void rejects(F action){bool failed=false;try{action();}catch(const std::exception&){failed=true;}check(failed,"Invalid script bundle accepted");}
int main(){
 const auto root=fs::temp_directory_path()/("retrorun-bundle-test-"+std::to_string(getpid()));fs::create_directories(root/"scripts/valid");
 try{
  std::ofstream(root/"scripts/valid/script.xml")<<"<script name=\"Synthetic utility\" version=\"1.0\" entry=\"run.sh\"/>";
  std::ofstream(root/"scripts/valid/run.sh")<<"#!/bin/sh\nprintf 'hello & <world>\\n'\npwd\n";
  // SD exFAT uses fmask=0133/noexec. Scripts must work without chmod.
  fs::permissions(root/"scripts/valid/run.sh",fs::perms::owner_read|fs::perms::owner_write);
  fs::create_directories(root/"scripts/invalid");std::ofstream(root/"scripts/invalid/script.xml")<<"<script name=\"Missing version\" entry=\"run.sh\"/>";
  fs::create_directory_symlink(root/"scripts/valid",root/"scripts/linked");
  fs::create_directories(root/"scripts/escape");std::ofstream(root/"scripts/escape/script.xml")<<"<script name=\"Escape\" version=\"1\" entry=\"../../outside.sh\"/>";
  fs::create_directories(root/"scripts/entry-link");std::ofstream(root/"scripts/entry-link/script.xml")<<"<script name=\"Linked\" version=\"1\" entry=\"run.sh\"/>";
  fs::create_symlink(root/"scripts/valid/run.sh",root/"scripts/entry-link/run.sh");
  std::map<std::string,std::string> args{{"--operation","scripts-list"},{"--root",root.string()}};
  pugi::xml_document list;script_bundles::handle(list.append_child("result"),args);
  auto result=list.child("result");check(result.attribute("invalid").as_uint()==4,"Invalid bundle count wrong");
  auto script=result.child("script");check(script && !script.next_sibling("script") && std::string(script.attribute("id").value())=="valid","Manifest filtering failed");
  args["--operation"]="scripts-run";args["--key"]="valid";args["--value"]=script.attribute("token").value();
  pugi::xml_document run;script_bundles::handle(run.append_child("result"),args);
  check(run.child("result").attribute("exit").as_int()==0,"Shell script failed without executable bit");
  const std::string output=run.child("result").child_value("output");check(output.find("hello & <world>")!=std::string::npos && output.find((root/"scripts/valid").string())!=std::string::npos,"Output or bundle working directory wrong");
  std::ofstream(root/"scripts/valid/run.sh",std::ios::app)<<"echo changed\n";
  rejects([&]{pugi::xml_document reply;script_bundles::handle(reply.append_child("result"),args);});
  std::ofstream(root/"scripts/valid/run.sh")<<"#!/bin/sh\nexec >/dev/null 2>&1\nsleep 0.3\n";
  pugi::xml_document refreshed;auto refreshedRoot=refreshed.append_child("result");auto listArgs=args;listArgs["--operation"]="scripts-list";script_bundles::handle(refreshedRoot,listArgs);
  args["--value"]=refreshedRoot.child("script").attribute("token").value();
  const auto cpuStart=std::clock();pugi::xml_document quiet;script_bundles::handle(quiet.append_child("result"),args);
  check(quiet.child("result").attribute("exit").as_int()==0 && double(std::clock()-cpuStart)/CLOCKS_PER_SEC<0.15,"Closed script output caused busy polling");
  args["--key"]="../valid";rejects([&]{pugi::xml_document reply;script_bundles::handle(reply.append_child("result"),args);});
  fs::remove_all(root);std::cout<<"Bundle manifest/name/version, confinement, drift, output and noexec-compatible shell execution passed\n";
 }catch(const std::exception& error){fs::remove_all(root);std::cerr<<error.what()<<'\n';return 1;}
}
