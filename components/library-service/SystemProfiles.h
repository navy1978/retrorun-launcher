#pragma once
#include <filesystem>
#include <pugixml.hpp>
// One-time OS provisioning; preserve existing profiles/custom settings and only
// extend recognized old default extension lists. No ROM traversal is involved.
void upgradeSystemProfiles(pugi::xml_node,const std::filesystem::path& factory,const std::filesystem::path& current,const std::filesystem::path& baseline);
