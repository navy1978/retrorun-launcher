#pragma once
#include <filesystem>
#include <cstdint>
#include <string>
#include <vector>

struct StateCore {
    std::filesystem::path path;
    std::string name,label,source,identity;
};
struct SavedState {
    int slot=0;
    std::uint64_t timestamp=0;
    std::filesystem::path path,preview;
    std::string id,compatibility,coreName,coreLabel,coreIdentity;
    std::filesystem::path corePath;
};
std::filesystem::path coreSaveDirectory(const std::filesystem::path& root,
    const StateCore& core,const std::string& legacyCore,bool isolate);
std::vector<SavedState> listSavedStates(const std::filesystem::path& root,
    const std::string& rom,const std::vector<StateCore>& cores,
    const std::string& legacyCore,bool isolate);
// Copy an explicitly selected legacy state into its core's own directory.
// Never overwrite a different slot or copy SRAM/memory cards across cores.
void stageSavedState(const SavedState& state,const std::filesystem::path& directory);
