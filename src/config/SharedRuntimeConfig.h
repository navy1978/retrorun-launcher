#pragma once
#include "model/System.h"
#include <filesystem>
#include <vector>
#include <stdexcept>

// Configuration policy shared by account and diagnostic clients. Lexical path
// normalization deliberately does not require the file to exist yet.
inline std::filesystem::path sharedRuntimeConfiguration(const std::vector<System>& systems,const std::filesystem::path& directory){
    std::filesystem::path shared;
    for(const auto& system:systems)if(system.retroRun && !system.retroRun->config.empty()){
        auto path=std::filesystem::path(system.retroRun->config);
        if(path.is_relative())path=directory/path;
        path=std::filesystem::absolute(path).lexically_normal();
        if(shared.empty())shared=path;
        else if(shared!=path)throw std::runtime_error("A shared RetroRun configuration is required");
    }
    return shared;
}
