#pragma once
#include "PosixProcess.h"
#include <optional>

struct LauncherSelection { std::string system, rom; };

// The GUI exits before this small, SDL-free supervisor takes over its PID.
class LauncherSession
{
public:
    LauncherSession(const char* executable, const std::string& systemsConfig,
                    const std::filesystem::path& statePath = {});
    std::vector<std::string> prepare(const LaunchRequest& request,
                                    const std::string& system,
                                    const std::string& rom) const;
    static int replace(const std::vector<std::string>& arguments);
    static std::optional<LauncherSelection> readSelection(
        const std::filesystem::path& path, const std::string& config);
    void saveSelection(const LauncherSelection& selection) const;
    std::vector<std::string> prepareRestart(const std::string& system,
                                            const std::string& rom) const;

private:
    std::filesystem::path launcher_, helper_, config_, statePath_;
};
