#pragma once
#include <string>
#include <vector>
#include <optional>

struct RetroRunConfig
{
    std::string executable = "retrorun";
    std::string core;
    std::string userCores = "/storage/cores";
    std::string systemCores = "/system/cores";
    std::string workingDirectory;
    std::string config;
    std::string saveDirectory;
    std::string systemDirectory;
};

struct System
{
    std::string name;
    std::string fullName;
    std::string path;
    std::vector<std::string> extensions;
    std::string platform;
    std::string theme;
    std::string command;
    std::optional<RetroRunConfig> retroRun;
};
