#include "platform/GameStorages.h"
#include "platform/StorageMountGuard.h"
#include "config/ESSystemsParser.h"
#include <cassert>
#include <fstream>
#include <unistd.h>
namespace fs=std::filesystem;
int main(){
    const auto folder=fs::temp_directory_path()/("rr-storages-"+std::to_string(getpid()));
    fs::create_directories(folder);struct Cleanup{fs::path path;~Cleanup(){fs::remove_all(path);}} cleanup{folder};
    const auto sd1=folder/"first",sd2=folder/"second";const std::string cid(32,'a');const auto volume=sd2/cid;
    fs::create_directories(sd1/"megadrive");fs::create_directories(volume/"genesis");
    const auto descriptor=folder/"roots",mounts=folder/"mounts";
    std::ofstream(descriptor)<<"sd1 "<<sd1.string()<<"\nsd2 "<<sd2.string()<<'\n';
    std::ofstream(mounts)<<"/dev/mmcblk0p3 "<<sd1.string()<<" exfat rw 0 0\n/dev/mmcblk1p3 "<<volume.string()<<" ext4 ro 0 0\n";
    setenv("DEVICE_NAME","RG351MP",1);
    auto roots=GameStorages::discover(descriptor,mounts);assert(roots.size()==2);assert(roots[1].readOnly&&roots[1].foreign&&roots[1].root==volume);
    assert(roots[1].label=="SD2");
    setenv("DEVICE_NAME","RG351P",1);
    const auto external=GameStorages::discover(descriptor,mounts);assert(external.size()==2 && external[1].id=="sd2" && external[1].label=="External storage");
    setenv("DEVICE_NAME","RG351MP",1);
    fs::create_directories(volume/"fbneo");std::ofstream(volume/"fbneo/test.zip")<<"fixture";
    System arcade;arcade.name="arcade";arcade.path=(sd1/"arcade").string();arcade.extensions={".zip"};
    assert(GameStorages::project(arcade,roots[0],roots[1],roots[0]).path!=(volume/"fbneo").string());
    auto fbneo=arcade;fbneo.name="fbneo";fbneo.path=(sd1/"fbneo").string();
    assert(GameStorages::project(fbneo,roots[0],roots[1],roots[0]).path==(volume/"fbneo").string());
    fbneo.name="fbneo-tate";fbneo.path=(sd1/"fbneo-tate").string();
    assert(GameStorages::project(fbneo,roots[0],roots[1],roots[0]).path!=(volume/"fbneo").string());
    System base;base.name="megadrive";base.fullName="Mega Drive";base.path=(sd1/"megadrive").string();base.extensions={".md"};base.retroRun=RetroRunConfig{};
    base.retroRun->saveDirectory=(sd1/"saves/megadrive").string();base.retroRun->systemDirectory=(sd1/"bios").string();
    assert(GameStorages::containingGames(roots,{base},folder).empty());
    std::ofstream(sd1/"megadrive/one.md")<<"own fixture";
    auto populated=GameStorages::containingGames(roots,{base},folder);assert(populated.size()==1&&populated[0].id=="sd1");
    std::ofstream(volume/"genesis/two.md")<<"own fixture";
    populated=GameStorages::containingGames(roots,{base},folder);assert(populated.size()==2);
    auto projected=GameStorages::project(base,roots[0],roots[1],roots[0]);
    assert(projected.path==(volume/"genesis").string());assert(projected.retroRun->systemDirectory==base.retroRun->systemDirectory);
    assert(projected.retroRun->saveDirectory==(sd1/".retrorun/foreign"/cid/"saves/megadrive").string());
    projected=GameStorages::project(base,roots[0],roots[1],roots[1]);assert(projected.retroRun->systemDirectory==(volume/"bios").string());
    fs::rename(volume/"genesis",volume/"own-genesis");
    fs::create_directory_symlink(sd1/"megadrive",volume/"genesis");
    fs::create_directory_symlink(sd1/"megadrive",volume/"megadrive");
    assert(GameStorages::containingGames(roots,{base},folder).size()==1);
    fs::remove(volume/"genesis");fs::remove(volume/"megadrive");fs::rename(volume/"own-genesis",volume/"genesis");
    const auto config=folder/"systems.cfg",copy=folder/"active.cfg";
    std::ofstream(config)<<"<systemList><system><name>megadrive</name><path>"<<base.path<<"</path><extension>.md</extension><retrorun><saveDirectory>"<<base.retroRun->saveDirectory<<"</saveDirectory><systemDirectory>"<<base.retroRun->systemDirectory<<"</systemDirectory></retrorun></system></systemList>";
    GameStorages::writeSystems(config,copy,roots[0],roots[1],roots[1]);
    const auto parsed=ESSystemsParser{}.parse(copy.string());assert(parsed.size()==1&&parsed[0].path==projected.path&&parsed[0].retroRun->systemDirectory==projected.retroRun->systemDirectory);
    assert(ESSystemsParser{}.parse(config.string())[0].path==base.path);
#ifdef __linux__
    const auto guardTable=folder/"guard-mounts";const std::string guarded="/storage/roms-sd2/"+cid;
    std::ofstream(guardTable)<<"/dev/mmcblk1p1 "<<guarded<<" ext4 ro 0 0\n";
    requireGameStorageMount(guarded+"/gb",false,guardTable);
    bool refused=false;try{requireGameStorageMount(guarded,true,guardTable);}catch(const std::exception&){refused=true;}assert(refused);
    std::ofstream(guardTable).close();refused=false;try{requireGameStorageMount(guarded,false,guardTable);}catch(const std::exception&){refused=true;}assert(refused);
#endif
    // A different physical CID produces different game/save/cache identities.
    const auto other=sd2/std::string(32,'b');auto another=roots[1];another.root=another.volumeRoot=other;
    assert(GameStorages::project(base,roots[0],another,another).retroRun->saveDirectory!=projected.retroRun->saveDirectory);
    std::ofstream(mounts)<<"/dev/mmcblk0p3 "<<sd1.string()<<" exfat rw 0 0\n";
    assert(GameStorages::discover(descriptor,mounts).size()==1);
    // Nested ROM folders do not move the BIOS folder into roms/bios.
    fs::create_directories(volume/"roms");std::ofstream(mounts)<<"/dev/mmcblk0p3 "<<sd1.string()<<" exfat rw 0 0\n/dev/mmcblk1p1 "<<volume.string()<<" vfat ro 0 0\n";
    roots=GameStorages::discover(descriptor,mounts);assert(roots[1].root==volume/"roms"&&roots[1].volumeRoot==volume);
    projected=GameStorages::project(base,roots[0],roots[1],roots[1]);assert(projected.retroRun->systemDirectory==(volume/"bios").string());
}
