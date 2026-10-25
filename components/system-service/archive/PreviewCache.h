#pragma once
#include <string>
#include <unistd.h>
namespace internet_archive {
inline std::string previewPath(pid_t owner){return "/tmp/retrorun-archive-preview-"+std::to_string(owner)+".image";}
inline void clearPreview(pid_t owner){const auto file=previewPath(owner);unlink(file.c_str());unlink((file+".part").c_str());}
}
