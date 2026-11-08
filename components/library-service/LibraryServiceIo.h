#pragma once
#include <pugixml.hpp>
#include <filesystem>
#include <sstream>
#include <stdexcept>
#include <fcntl.h>
#include <unistd.h>
namespace library_service {
inline void atomicWrite(const std::string& bytes,const std::filesystem::path& file){
 if(bytes.size()>16*1024*1024)throw std::runtime_error("Library index limit reached");
 std::filesystem::create_directories(file.parent_path());auto tmp=file.string()+".XXXXXX";int fd=mkstemp(tmp.data());if(fd<0)throw std::runtime_error("Cannot create library index");
 try{std::size_t used=0;while(used<bytes.size()){auto n=write(fd,bytes.data()+used,bytes.size()-used);if(n<0 && errno==EINTR)continue;if(n<=0)throw std::runtime_error("Cannot write library index");used+=n;}if(fsync(fd))throw std::runtime_error("Cannot sync library index");close(fd);fd=-1;if(rename(tmp.c_str(),file.c_str()))throw std::runtime_error("Cannot replace library index");}catch(...){if(fd>=0)close(fd);unlink(tmp.c_str());throw;}
}
inline void atomicSave(const pugi::xml_document& doc,const std::filesystem::path& file){std::ostringstream out;doc.save(out,"",pugi::format_raw);atomicWrite(out.str(),file);}
}
