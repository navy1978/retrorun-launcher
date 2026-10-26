#include "LaunchPreparation.h"
#include "GameLauncher.h"
#include "ServiceJob.h"
#include <pugixml.hpp>
#include <poll.h>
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
        const auto pending=stageActivity(session.activityService(),file,selection.system,selection.rom,started);
        arguments=session.prepare(request,selection.system,selection.rom,selection.section,pending,file,started);
    }catch(const std::exception& error){std::cerr<<"Cannot record activity: "<<error.what()<<'\n';}
    return arguments;
}

std::filesystem::path stageActivity(const std::filesystem::path& service,const std::filesystem::path& file,
    const std::string& system,const std::string& rom,std::uint64_t when)
{
    ServiceJob job;
    if(!job.start(service,{"--operation","stage","--activity",file.string(),"--system",system,"--rom",rom,"--launched",std::to_string(when)}, {},2))
        throw std::runtime_error("Activity service unavailable");
    while(!job.poll())::poll(nullptr,0,5);
    if(!job.succeeded())throw std::runtime_error("Cannot prepare activity checkpoint");
    pugi::xml_document response;
    if(!response.load_string(job.response().c_str()))throw std::runtime_error("Invalid activity response");
    const std::filesystem::path pending=response.child("libraryResults").attribute("pending").value();
    if(pending!=std::filesystem::absolute(file).string()+".pending")throw std::runtime_error("Invalid activity checkpoint path");
    return pending;
}
