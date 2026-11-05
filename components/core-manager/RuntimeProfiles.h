#pragma once
#include <pugixml.hpp>
#include <filesystem>
#include <string>
#include <map>
#include "CoreOptions.h"

struct RuntimeProfile {
    std::filesystem::path basePath;
    std::string baseText;
    std::map<std::string,std::string> baseValues,overrides,managedSettings;
    std::string warning;
    bool manualCore=false;
};
RuntimeProfile runtimeProfile(pugi::xml_node output,pugi::xml_node launch,pugi::xml_node system,pugi::xml_node game,pugi::xml_node scope,const std::filesystem::path& base,bool gameScope,const CoreOptions& options={},pugi::xml_node global={},pugi::xml_node core={});
void setRuntimeSetting(pugi::xml_node scope,const std::string& key,const std::string& value,const CoreOptions& options={});
std::filesystem::path materializeProfile(const RuntimeProfile& profile,const std::filesystem::path& preferences);
