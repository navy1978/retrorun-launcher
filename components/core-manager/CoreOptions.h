#pragma once
#include <filesystem>
#include <string>
#include <vector>

struct CoreOptionValue {std::string value,label;};
struct CoreOption {std::string key,label,defaultValue;std::vector<CoreOptionValue> values;std::string description,category;};
struct CoreOptions {std::string core;std::vector<CoreOption> definitions;std::string identity;};
CoreOptions loadCoreOptions(const std::filesystem::path& core,const std::filesystem::path& directory);
