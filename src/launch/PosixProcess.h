#pragma once
#include <filesystem>
#include <string>
#include <vector>

struct LaunchRequest
{
    // Absolute executable path followed by individual, unquoted arguments.
    std::vector<std::string> arguments;
    std::filesystem::path workingDirectory;
    std::filesystem::path corePath, systemDirectory;
};

struct LaunchResult
{
    int exitCode = -1;
    int signal = 0;
    std::string error;
    bool succeeded() const { return error.empty() && signal == 0 && exitCode == 0; }
};

// Synchronous by design: no launcher rendering or scanning while the child runs.
LaunchResult runProcess(const LaunchRequest& request);
