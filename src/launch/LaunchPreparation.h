#pragma once
#include "CoreServiceClient.h"
#include "FirmwareCheck.h"
#include "LauncherSession.h"
#include "model/System.h"
#include "model/Game.h"

struct PreparedGame {
    LaunchRequest request;
    std::optional<CoreSelection> stateChoice;
    std::optional<FirmwareWarning> firmware;
};
// Backend policy: resolution, explicit resume arguments and firmware preflight.
// The application only presents choices/warnings and hands off a valid request.
PreparedGame prepareGame(const System& system,const Game& game,
    const std::filesystem::path& configuration,const std::filesystem::path& systems,
    const std::filesystem::path& coreService,bool firmwareAcknowledged=false,int resumeSlot=-1,const std::string& resumeState={});
std::vector<std::string> prepareTrackedSession(const LauncherSession& session,
    const LaunchRequest& request,const LauncherSelection& selection,
    const std::filesystem::path& activityFile);

// Optional history transaction is owned by the library worker, never the view.
std::filesystem::path stageActivity(const std::filesystem::path& service,const std::filesystem::path& file,
    const std::string& system,const std::string& rom,std::uint64_t when);
