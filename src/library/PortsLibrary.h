#pragma once
#include "config/GamelistParser.h"
#include "launch/PosixProcess.h"
#include <algorithm>
#include <cctype>
#include <stdexcept>

namespace ports {
inline std::string lower(std::string value){for(auto& c:value)c=static_cast<char>(std::tolower(static_cast<unsigned char>(c)));return value;}
inline bool isManager(const std::filesystem::path& path){return lower(path.filename().string())=="portmaster.sh";}
inline std::filesystem::path scriptPath(const std::filesystem::path& root,const std::filesystem::path& path){
    const auto base=std::filesystem::weakly_canonical(root),script=std::filesystem::canonical(path);
    if(script.parent_path()!=base || lower(script.extension().string())!=".sh" || !std::filesystem::is_regular_file(script))
        throw std::runtime_error("Port script must be a regular .sh file in the ports folder.");
    return script;
}
inline std::vector<Game> scan(const std::filesystem::path& root){
    std::vector<Game> games;if(!std::filesystem::exists(root))return games;
    const auto metadata=GamelistParser{}.parse(root/"gamelist.xml");
    for(const auto& entry:std::filesystem::directory_iterator(root)){
        if(entry.path().filename().string().front()=='.' || lower(entry.path().extension().string())!=".sh" || isManager(entry.path()) || !entry.is_regular_file())continue;
        std::filesystem::path path;try{path=scriptPath(root,entry.path());}catch(const std::exception&){continue;}
        Game game;const auto found=metadata.find(std::filesystem::absolute(entry.path()).lexically_normal().string());if(found!=metadata.end())game=found->second;
        game.path=path.string();if(game.name.empty())game.name=entry.path().stem().string();
        game.systemId="ports";game.systemTitle="Ports";game.logicalRoot=root.string();game.relativePath=entry.path().filename().string();games.push_back(std::move(game));
    }
    std::sort(games.begin(),games.end(),[](const auto& a,const auto& b){return lower(a.name)<lower(b.name);});return games;
}
inline LaunchRequest prepare(const std::filesystem::path& root,const std::filesystem::path& path){
    const auto script=scriptPath(root,path);LaunchRequest request;
    request.arguments={"/bin/bash",script.string()};request.workingDirectory=root;return request;
}
}
