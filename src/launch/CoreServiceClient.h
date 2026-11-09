#pragma once
#include <filesystem>
#include "PosixProcess.h"
#include "FirmwareCheck.h"
#include <cstdint>
#include <string>
#include <vector>
#include <utility>

struct CoreChoice { std::string core,source,label;bool active=false; };
struct RuntimeChoice {std::string value,label;bool active=false;std::string display;};
struct RuntimeSetting {std::string key,label,value,origin,display,group;bool overridden=false,positive=false;std::vector<RuntimeChoice> choices;std::string description,category;};
struct StateSlot {int slot=0;std::uint64_t timestamp=0;std::filesystem::path preview;std::string compatibility="unknown",id,core,coreLabel,coreIdentity;};
struct CoreSelection { std::filesystem::path path,config;std::string warning,recommendedState;std::vector<CoreChoice> choices;std::vector<RuntimeSetting> settings;std::vector<StateSlot> states;int recommendedSlot=0;bool chooseState=false;std::optional<LaunchRequest> launch;std::optional<FirmwareWarning> firmware; };

// IPC only. Compatibility, preference persistence and precedence belong to the
// autonomous backend, never to the SDL renderer or this client.
class CoreServiceClient {
public:
    CoreServiceClient(std::filesystem::path executable,std::filesystem::path systems,std::filesystem::path preferences)
        :executable_(std::move(executable)),systems_(std::move(systems)),preferences_(std::move(preferences)){}
    bool available() const;
    CoreSelection query(const std::string& operation,const std::string& system,const std::string& rom={},const CoreChoice& choice={},const std::string& key={},const std::string& value={},int resumeSlot=-1,bool firmwareAcknowledged=false,const std::string& resumeState={})const;
private:
    std::filesystem::path executable_,systems_,preferences_;
};
