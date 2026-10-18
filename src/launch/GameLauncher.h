#pragma once
#include "PosixProcess.h"
#include "model/Game.h"
#include "model/System.h"

class GameLauncher
{
public:
    // Resolves/validates once per launch, before the UI is hidden. Throws on
    // invalid configuration. Relative config paths use the systems XML folder.
    LaunchRequest prepare(const System& system, const Game& game,
                          const std::filesystem::path& configDirectory) const;
    LaunchResult launch(const LaunchRequest& request) const { return runProcess(request); }
};
