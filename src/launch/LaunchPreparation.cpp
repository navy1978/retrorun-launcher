#include "LaunchPreparation.h"
#include "GameLauncher.h"
#include "library/RecentGames.h"
#include <ctime>
#include <stdexcept>
#include <iostream>

PreparedGame prepareGame(const System& system,const Game& game,
    const std::filesystem::path& configuration,const std::filesystem::path& systems,
    const std::filesystem::path& coreService,bool firmwareAcknowledged,int resumeSlot,const std::string& resumeState)
{
    if(resumeSlot < -1 || resumeSlot>4)throw std::runtime_error("Invalid resume slot");
    PreparedGame prepared;auto effective=system;
    if(effective.retroRun){
        const CoreServiceClient cores(coreService,systems,configuration/"retrorun-profiles.xml");
        if(cores.available()){
            auto selected=cores.query("prepare",system.name,game.path,{}, {}, {},resumeSlot,firmwareAcknowledged,resumeState);
            if(selected.chooseState)prepared.stateChoice=std::move(selected);
            else{prepared.request=std::move(*selected.launch);prepared.firmware=std::move(selected.firmware);}
            return prepared;
        }else if(std::filesystem::exists(configuration/"retrorun-profiles.xml"))throw std::runtime_error("Core service unavailable");
    }
    prepared.request=GameLauncher().prepare(effective,game,configuration);
    if(resumeSlot>=0){
        if(!effective.retroRun)throw std::runtime_error("State resume requires RetroRun");
        const auto at=prepared.request.arguments.end()-2;
        if(resumeSlot==0)prepared.request.arguments.insert(at,"--start-new");
        else prepared.request.arguments.insert(at,{"--resume-slot",std::to_string(resumeSlot)});
    }
    if(!firmwareAcknowledged)prepared.firmware=checkFirmware(prepared.request,system.name);
    return prepared;
}
std::vector<std::string> prepareTrackedSession(const LauncherSession& session,
    const LaunchRequest& request,const LauncherSelection& selection,const std::filesystem::path& file)
{
    // Validate the handoff before creating a pending activity record. Failure to
    // record optional history must not prevent an otherwise valid game launch.
    auto arguments=session.prepare(request,selection.system,selection.rom,selection.section);
    try{
        const auto started=static_cast<std::uint64_t>(std::time(nullptr));
        const auto pending=RecentGames::stage(file,selection.system,selection.rom,started);
        arguments=session.prepare(request,selection.system,selection.rom,selection.section,pending,file,started);
    }catch(const std::exception& error){std::cerr<<"Cannot record activity: "<<error.what()<<'\n';}
    return arguments;
}
