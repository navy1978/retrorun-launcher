#include "launch/StateIdentity.h"
#include <iostream>
#include <stdexcept>
#include <unistd.h>
namespace fs=std::filesystem;
namespace identity=rr::state_identity;
static void require(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
int main(){
 const auto root=fs::temp_directory_path()/("rr-state-identity-"+std::to_string(getpid()));
 struct Cleanup{fs::path path;~Cleanup(){std::error_code error;fs::remove_all(path,error);}} cleanup{root};
 try{
  fs::create_directories(root);const auto rom=root/"Game.gb",core=root/"core.so",state=root/"Game.rrstate.auto";
  std::ofstream(rom)<<"synthetic ROM";std::ofstream(core)<<"synthetic core";std::ofstream(state)<<"slot";
  const auto coreKey=identity::hashFile(core),romKey=identity::romKey(rom);
  require(!coreKey.empty() && !romKey.empty(),"Missing identity");
  identity::Record record{{"core",coreKey},{"rom",romKey},{"platform",identity::platform()},{"bytes","4"},{"hash",identity::hashFile(state)}};
  require(identity::write(state,record),"Atomic sidecar failed");
  require(identity::read(state)==record,"Round trip failed");
  require(identity::compatibility(record,coreKey,romKey)=="compatible","Compatible state rejected");
  require(identity::compatibility(record,"different",romKey)=="incompatible","Core mismatch accepted");
  require(identity::compatibility(record,coreKey,"different")=="incompatible","ROM mismatch accepted");
  require(identity::compatibility(record,"different",{})=="incompatible","Disc uncertainty hid known core mismatch");
  record.erase("hash");require(identity::compatibility(record,coreKey,romKey)=="unknown","Incomplete sidecar claimed verification");
  require(identity::compatibility({},coreKey,romKey)=="unknown","Legacy state misclassified");
  std::ofstream(root/"Game.cue")<<"FILE track.bin BINARY";
  require(identity::romKey(root/"Game.cue").empty(),"Descriptor tracks incorrectly claimed verified");
  std::ofstream(identity::sidecar(state))<<"RRIDENTITY1\ncore \"first\"\ncore \"duplicate\"\n";
  require(identity::read(state).empty(),"Duplicate metadata accepted");
  fs::remove(identity::sidecar(state));fs::create_symlink(rom,identity::sidecar(state));
  require(identity::read(state).empty(),"Symlink metadata followed");
  require(!identity::write(state,{{"bad key","value"}}),"Invalid key accepted");
  require(identity::hashFile(state)==identity::hashBytes("slot",4),"Streaming checksum differs");
  std::cout<<"State identity: compatibility, missing/legacy metadata, disc uncertainty, atomic files and checksums passed\n";
 }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
