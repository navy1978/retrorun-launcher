#include "launch/FirmwareCheck.h"
#include "catalog/SystemCatalog.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>
namespace fs=std::filesystem;
void require(bool ok,const char* message){if(!ok)throw std::runtime_error(message);}
void file(const fs::path& path,std::size_t size,bool psx=false){std::string bytes(size,'\0');if(psx)bytes.replace(0x12c,13,"PS compatible");std::ofstream(path,std::ios::binary).write(bytes.data(),bytes.size());}
int main(){
 const auto root=fs::temp_directory_path()/("retrorun-firmware-"+std::to_string(getpid()));
 struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{root};
 try{
  fs::create_directories(root/"bios");LaunchRequest request;request.systemDirectory=root/"bios";
  for(const auto& entry:systemCatalog){request.corePath=entry.core;if(entry.firmware!=FirmwarePolicy::ExternalRecommended && entry.firmware!=FirmwarePolicy::RegionalRequired && entry.firmware!=FirmwarePolicy::SaturnRequired && entry.firmware!=FirmwarePolicy::NaomiRequired && entry.firmware!=FirmwarePolicy::AtomiswaveRequired)require(!checkFirmware(request,std::string(entry.id)),"Optional/non-BIOS systems must not warn");}
  request.corePath="/storage/cores/pcsx_rearmed_libretro.so";
  auto warning=checkFirmware(request,"psx");require(warning && !warning->required && warning->directory==root/"bios","PCSX HLE must be a recommendation, not a mandatory BIOS claim");
  file(root/"bios/scph5501.bin",512*1024);require(bool(checkFirmware(request,"psx")),"Random data must not be accepted as a BIOS");
  file(root/"bios/renamed.bin",512*1024,true);require(!checkFirmware(request,"psx"),"Pinned PCSX signature/renamed BIOS not recognized");
  fs::remove(root/"bios/renamed.bin");request.corePath="unknown_libretro.so";require(!checkFirmware(request,"psx"),"Unknown user core requirements must not be guessed");
  request.corePath="genesis_plus_gx_libretro.so";require(!checkFirmware(request,"megadrive"),"Cartridge Genesis must not require Mega CD BIOS");
  warning=checkFirmware(request,"segacd");require(warning && warning->required,"Missing Mega CD firmware must warn");
  file(root/"bios/bios_CD_U.bin",1);require(bool(checkFirmware(request,"segacd")),"Truncated firmware accepted");
  file(root/"bios/bios_CD_U.bin",128*1024);require(!checkFirmware(request,"segacd"),"Do not require all three regional BIOS together");
  request.systemDirectory=root/"nonexistent";require(bool(checkFirmware(request,"segacd")),"Missing firmware directory must warn safely");
  request.systemDirectory=root/"bios";request.corePath="yabasanshiro_libretro.so";
  request.corePath="yabadabadoo_libretro.so";require(checkFirmware(request,"saturn")->required,"Alternative Saturn core must retain its BIOS preflight");request.corePath="yabasanshiro_libretro.so";
  require(checkFirmware(request,"saturn")->required,"Saturn BIOS absence must warn");file(root/"bios/sega_101.bin",512*1024);require(!checkFirmware(request,"saturn"),"Saturn alternate BIOS name");
  request.corePath="flycast2022_libretro.so";require(checkFirmware(request,"naomi")->required && checkFirmware(request,"atomiswave")->required,"Arcade firmware absence must warn");
  fs::create_directories(root/"bios/dc");std::ofstream(root/"bios/dc/naomi.zip",std::ios::binary)<<std::string("PK\x03\x04",4)+std::string(18,'\0');require(!checkFirmware(request,"naomi"),"Naomi firmware ZIP location");
  request.corePath.clear();require(!checkFirmware(request,"segacd"),"Legacy shell command requirements must not be guessed");
  std::cout<<"Firmware requirements, optional HLE, actual core identity and candidate validation passed\n";
 }catch(const std::exception& e){std::cerr<<e.what()<<'\n';return 1;}
}
