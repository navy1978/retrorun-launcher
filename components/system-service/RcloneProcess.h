#pragma once
#include <cstdint>
#include <string>
#include <vector>
namespace backup_restore {
// An on-demand child in ServiceJob's process group; never invokes a shell.
std::string rcloneRun(const std::string& config,const std::vector<std::string>& arguments,
                      std::size_t outputLimit=65536,std::uint64_t fileLimit=0,
                      std::uint64_t progressBase=0,std::uint64_t progressTotal=0,std::uint64_t progressFile=0);
}
