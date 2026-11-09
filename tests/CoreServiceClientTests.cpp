#include "launch/CoreServiceClient.h"
#include "launch/StateIdentity.h"
#include "launch/GameLauncher.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <chrono>
#include <algorithm>
#include <sys/wait.h>
#include <unistd.h>

namespace fs=std::filesystem;
void require(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
template<class F> void fails(F operation){bool failed=false;try{operation();}catch(const std::exception&){failed=true;}require(failed,"Invalid IPC result accepted");}
int main(int argc,char** argv){
    if(argc>2 && std::string(argv[1])=="--operation"){
        const std::string mode=argv[2];
        if(mode=="hang"){close(STDOUT_FILENO);sleep(5);return 0;}
        if(mode=="oversize")std::cout<<std::string(514*1024,'x');
        else if(mode=="error")std::cout<<"<coreSelection error=\"Backend rejected selection\"/>";
        else std::cout<<"not XML";
        return 0;
    }
    const auto root=fs::temp_directory_path()/("core-client-"+std::to_string(getpid()));
    try{
        require(argc==2,"Service executable missing");fs::create_directories(root/"stable");fs::create_directories(root/"user");
        const auto config=root/"systems.xml",prefs=root/"retrorun-profiles.xml",rom=root/"game & ' .gb";
        std::ofstream(root/"stable/one.so")<<"fixture";std::ofstream(root/"user/one.so")<<"fixture";std::ofstream(rom)<<"fixture";
        std::ofstream(root/"retrorun.cfg")<<"retrorun_aspect_ratio = auto\n";
        std::ofstream(config)<<"<systemList><system><name>gb</name><path>/tmp</path><retrorun><executable>/bin/true</executable><core>one.so</core><systemCores>stable</systemCores><userCores>user</userCores><config>retrorun.cfg</config></retrorun></system></systemList>";
        CoreServiceClient client(fs::absolute(argv[1]),config,prefs);
        require(client.available(),"Actual core backend missing");
        const auto initial=client.query("list","gb",rom.string());require(initial.choices.size()==3,"Installed stable/user choices missing");
        client.query("set","gb",rom.string(),{"one.so","system","",false});
        client.query("set-setting","gb",rom.string(),{},"retrorun_aspect_ratio","4:3");
        const auto listed=client.query("list","gb",rom.string());
        const auto ratio=std::find_if(listed.settings.begin(),listed.settings.end(),[](const RuntimeSetting& item){return item.key=="retrorun_aspect_ratio";});
        require(ratio!=listed.settings.end() && ratio->display=="4:3" && !ratio->choices.empty() && ratio->choices.front().display=="Auto (core)","Inherited value was lost or confused with the current override over IPC");
        const auto selected=client.query("resolve","gb",rom.string());require(selected.path==root/"stable/one.so","Game override resolution failed over IPC");
        System system;system.retroRun=RetroRunConfig{};system.retroRun->executable=fs::absolute(argv[0]).string();
        system.retroRun->core=selected.path.string();system.retroRun->workingDirectory=root.string();
        system.retroRun->config=selected.config.string();
        Game game;game.path=rom.string();const auto request=GameLauncher{}.prepare(system,game,root);
        require(request.corePath==selected.path && request.arguments[request.arguments.size()-2]==selected.path,"Resolved core did not reach actual launch preparation");
        require(request.arguments[1]=="-c" && request.arguments[2]==selected.config,"Resolved runtime profile did not reach the RetroRun CLI");
        auto prepared=client.query("prepare","gb",rom.string());
        require(prepared.launch && !prepared.chooseState && prepared.launch->corePath==selected.path,"Autonomous backend did not prepare the resolved launch");
        require(prepared.launch->arguments.back()==rom && prepared.launch->arguments[1]=="-c","Prepared launch lost literal ROM identity or effective config");
        prepared=client.query("prepare","gb",rom.string(),{}, {}, {},0);
        require(std::find(prepared.launch->arguments.begin(),prepared.launch->arguments.end(),"--start-new")!=prepared.launch->arguments.end(),"Backend did not prepare explicit new-game launch");
        fails([&]{client.query("prepare","gb",rom.string(),{}, {}, {},4);});
        const auto state=root/(rom.stem().string()+".rrstate.auto");
        require(client.query("states","gb",rom.string()).states.empty(),"Missing states were invented");
        std::ofstream(state)<<"slot1";std::ofstream(state.string()+"2")<<"slot3";std::ofstream(state.string()+".png")<<"fixture";
        fs::last_write_time(state,fs::file_time_type::clock::now()-std::chrono::hours(1));
        auto states=client.query("states","gb",rom.string());
        require(states.states.size()==2 && states.states[0].slot==1 && states.states[1].slot==3,"Actual numbered slots not returned");
        require(states.recommendedSlot==0 && states.states[0].compatibility=="unknown" && states.states[0].preview==state.string()+".png","Latest slot/sidecar selection failed");
        require(states.states[1].preview.empty(),"Old state was given an invented preview");
        std::ofstream(state.string()+"1"); // Empty/incomplete slot is not resumable.
        require(client.query("states","gb",rom.string()).states.size()==2,"Empty state was offered");
        prepared=client.query("prepare","gb",rom.string());
        require(prepared.chooseState && !prepared.launch && prepared.states.size()==2,"Backend must return a state choice before creating a launch");
        prepared=client.query("prepare","gb",rom.string(),{}, {}, {},3);
        const auto resume=std::find(prepared.launch->arguments.begin(),prepared.launch->arguments.end(),"--resume-slot");
        require(resume!=prepared.launch->arguments.end() && *std::next(resume)=="3","Backend lost explicit slot selection");
        const auto latest=fs::path(state.string()+".latest");std::ofstream(latest)<<"latest";
        rr::state_identity::Record identity{{"core",rr::state_identity::hashFile(root/"stable/one.so")},{"rom",rr::state_identity::romKey(rom)},
            {"platform",rr::state_identity::platform()},{"bytes","6"},{"hash",rr::state_identity::hashFile(latest)}};
        require(rr::state_identity::write(latest,identity),"Latest identity write failed");
        states=client.query("states","gb",rom.string());require(states.states.size()==3 && states.recommendedSlot==4 && states.states.back().compatibility=="compatible","Verified latest session missing");
        prepared=client.query("prepare","gb",rom.string(),{}, {}, {},4);
        const auto latestArg=std::find(prepared.launch->arguments.begin(),prepared.launch->arguments.end(),"--resume-slot");
        require(latestArg!=prepared.launch->arguments.end() && *std::next(latestArg)=="4","Latest session launch not prepared");
        std::ofstream(latest)<<"broken";fails([&]{client.query("prepare","gb",rom.string(),{}, {}, {},4);});
        std::ofstream(root/"stable/one.so")<<"different core";
        states=client.query("states","gb",rom.string());require(states.states.back().compatibility=="compatible","Original core still installed as a user core was not found");
        fs::remove(root/"user/one.so");
        states=client.query("states","gb",rom.string());require(states.states.back().compatibility=="incompatible","Changed core without an installed original was accepted");
        fails([&]{client.query("prepare","gb",rom.string(),{}, {}, {},4);});
        std::ifstream old(state);std::string oldBytes;old>>oldBytes;require(oldBytes=="slot1","Manual slot was modified");
        std::ofstream(root/"stable/genesis_plus_gx_libretro.so")<<"fixture";
        std::ofstream(config)<<"<systemList><system><name>segacd</name><path>/tmp</path><retrorun><executable>/bin/true</executable><core>genesis_plus_gx_libretro.so</core><systemCores>stable</systemCores><userCores>user</userCores></retrorun></system></systemList>";
        prepared=client.query("prepare","segacd",rom.string(),{}, {}, {},0);
        require(prepared.launch && prepared.firmware && prepared.firmware->required,"Firmware preflight must be returned by the autonomous backend");
        prepared=client.query("prepare","segacd",rom.string(),{}, {}, {},-1,true);
        require(prepared.launch && !prepared.firmware,"Acknowledged firmware warning must not loop");
        CoreServiceClient fake(fs::absolute(argv[0]),config,prefs);
        for(const auto* mode:{"garbage","error","oversize"})fails([&]{fake.query(mode,"gb");});
        const auto start=std::chrono::steady_clock::now();fails([&]{fake.query("hang","gb");});
        const auto elapsed=std::chrono::steady_clock::now()-start;require(elapsed<std::chrono::seconds(4),"Client did not bound backend time");
        int status;require(waitpid(-1,&status,WNOHANG)==-1 && errno==ECHILD,"Backend child was left unreaped");
        fs::remove_all(root);std::cout<<"Core backend IPC, precedence and launch integration passed\n";return 0;
    }catch(const std::exception& error){std::cerr<<error.what()<<'\n';fs::remove_all(root);return 1;}
}
