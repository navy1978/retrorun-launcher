#pragma once
#include "config/ESSystemsParser.h"
#include "library/RomScanner.h"
#include <pugixml.hpp>
namespace demo_scene {
inline bool videoContent(const std::filesystem::path& path){
 auto ext=path.extension().string();for(auto& c:ext)if(c>='A' && c<='Z')c+=32;
 return ext==".mp4" || ext==".webm" || ext==".mkv" || ext==".mov" || ext==".avi" || ext==".mpg" || ext==".mpeg";
}
inline std::filesystem::path libraryPath(const std::filesystem::path& systems,const std::filesystem::path& preferences){
 namespace fs=std::filesystem;pugi::xml_document doc;const auto config=preferences/"launcher.xml";
 if(fs::exists(config) && (fs::file_size(config)>1024*1024 || !doc.load_file(config.c_str())))throw std::runtime_error("Invalid launcher settings");
 const std::string configured=doc.child("launcher").child_value("demoScenePath");
 if(!configured.empty()){System location;location.path=configured;return RomScanner::resolveRomPath(location,systems.parent_path());}
 for(const auto& s:ESSystemsParser().parse(systems.string()))if(s.name=="dos" || s.name=="msdos")return RomScanner::resolveRomPath(s,systems.parent_path()).parent_path()/"demoscene";
 return "/roms/demoscene";
}
}
