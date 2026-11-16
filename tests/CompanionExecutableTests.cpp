#include "platform/CompanionExecutable.h"
#include <fstream>
#include <iostream>
#include <sys/stat.h>
#include <stdexcept>
int main(){
 namespace fs=std::filesystem;const auto root=fs::temp_directory_path()/("rr-companion-"+std::to_string(getpid()));
 struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}}cleanup{root};
 try{const auto local=root/"preview",installed=root/"installed";fs::create_directories(local);fs::create_directories(installed);
 auto require=[](bool value){if(!value)throw std::runtime_error("Companion selection failed");};
 require(companionExecutable(local,"worker",installed)==local/"worker");
 std::ofstream(installed/"worker")<<"#!/bin/sh\nexit 0\n";chmod((installed/"worker").c_str(),0755);
 require(companionExecutable(local,"worker",installed)==installed/"worker");
 fs::create_directory(local/"worker");require(companionExecutable(local,"worker",installed)==installed/"worker");fs::remove(local/"worker");
 std::ofstream(local/"worker")<<"not executable";chmod((local/"worker").c_str(),0644);require(companionExecutable(local,"worker",installed)==installed/"worker");
 chmod((local/"worker").c_str(),0755);require(companionExecutable(local,"worker",installed)==local/"worker");
 std::cout<<"Companion preference, installed fallback and unavailable handling passed\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
