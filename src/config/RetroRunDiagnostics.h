#pragma once
#include <filesystem>
#include <string>

struct RetroRunDiagnostics {
    std::string level="INFO";
    bool fileLogging=false;
    static RetroRunDiagnostics load(const std::filesystem::path& config);
    // Patch only the requested key; other settings/comments remain unchanged.
    static void setLevel(const std::filesystem::path& config,const std::string& level);
    static void setFileLogging(const std::filesystem::path& config,bool enabled);
};
