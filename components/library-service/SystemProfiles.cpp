#include "SystemProfiles.h"
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <set>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
namespace {
struct File{int fd;~File(){if(fd>=0)close(fd);}};
std::string read(const std::filesystem::path& path){
    File file{open(path.c_str(),O_RDONLY|O_NOFOLLOW|O_NONBLOCK|O_CLOEXEC)};struct stat info{};
    if(file.fd<0 || fstat(file.fd,&info) || !S_ISREG(info.st_mode) || info.st_size>4*1024*1024)throw std::runtime_error("Invalid system profile file");
    std::string bytes;char buffer[4096];ssize_t n;
    while((n=::read(file.fd,buffer,sizeof(buffer)))>0){bytes.append(buffer,n);if(bytes.size()>4*1024*1024)throw std::runtime_error("System profile file is too large");}
    if(n<0)throw std::runtime_error("Cannot read system profiles");return bytes;
}
void writeAll(int fd,const std::string& text){std::size_t used=0;while(used<text.size()){const auto n=write(fd,text.data()+used,text.size()-used);if(n<0 && errno==EINTR)continue;if(n<=0)throw std::runtime_error("Cannot write system profiles");used+=n;}if(fsync(fd))throw std::runtime_error("Cannot sync system profiles");}
pugi::xml_node find(pugi::xml_node root,const std::string& id){for(auto item:root.children("system"))if(id==item.child_value("name"))return item;return {};}
void validate(pugi::xml_node root){
    if(!root)throw std::runtime_error("Expected systemList configuration");std::set<std::string> names;
    for(auto item:root.children("system")){const std::string name=item.child_value("name");if(name.empty() || !names.insert(name).second)throw std::runtime_error("Duplicate or empty system ID");}
}
}
void upgradeSystemProfiles(pugi::xml_node result,const std::filesystem::path& factory,const std::filesystem::path& current,const std::filesystem::path& baseline){
    const auto original=read(current);pugi::xml_document defaults,existing,legacy;
    const auto newText=read(factory),oldText=read(baseline);
    if(!defaults.load_buffer(newText.data(),newText.size()) || !existing.load_buffer(original.data(),original.size(),pugi::parse_default|pugi::parse_comments) || !legacy.load_buffer(oldText.data(),oldText.size()))throw std::runtime_error("Cannot parse system profiles");
    auto target=existing.child("systemList");validate(target);validate(defaults.child("systemList"));validate(legacy.child("systemList"));unsigned added=0,extended=0;
    for(auto source:defaults.child("systemList").children("system")){
        const std::string id=source.child_value("name");auto profile=find(target,id);
        if(!profile){target.append_copy(source);++added;continue;}
        const auto previous=find(legacy.child("systemList"),id);
        auto runtime=profile.child("retrorun");const auto shipped=source.child("retrorun");
        if(runtime && shipped){
            const auto oldCore=previous.child("retrorun").child_value("core");
            const std::string currentCore=runtime.child_value("core");
            bool factoryCore=*oldCore && currentCore==oldCore;
            for(auto old:previous.child("retrorun").child("cores").children("core"))if(currentCore==old.child_value())factoryCore=true;
            if(factoryCore && currentCore!=shipped.child_value("core")){
                runtime.child("core").text().set(shipped.child_value("core"));
                if(shipped.child("core").attribute("label")){auto label=runtime.child("core").attribute("label");if(!label)label=runtime.child("core").append_attribute("label");label=shipped.child("core").attribute("label").value();}
                ++extended;
            }
            auto choices=runtime.child("cores");
            for(auto choice:shipped.child("cores").children("core")){
                bool exists=false;for(auto value:choices.children("core"))if(std::string(value.child_value())==choice.child_value()){exists=true;break;}
                if(!exists){if(!choices)choices=runtime.append_child("cores");choices.append_copy(choice);++extended;}
            }
            // A custom default remains authoritative, but must not hide the
            // newly shipped default from the list of compatible alternatives.
            const std::string shippedCore=shipped.child_value("core");
            if(!shippedCore.empty() && shippedCore!=runtime.child_value("core")){
                bool exists=false;for(auto value:choices.children("core"))if(shippedCore==value.child_value()){exists=true;break;}
                if(!exists){if(!choices)choices=runtime.append_child("cores");choices.append_copy(shipped.child("core"));++extended;}
            }
            for(const auto* field:{"legacySaveCore"})if(shipped.child(field) && !runtime.child(field)){runtime.append_copy(shipped.child(field));++extended;}
        }
        if(previous && std::string(profile.child_value("extension"))==previous.child_value("extension") && std::string(profile.child_value("extension"))!=source.child_value("extension")){
            auto extensions=profile.child("extension");if(!extensions)extensions=profile.append_child("extension");extensions.text().set(source.child_value("extension"));++extended;
        }
    }
    if(added || extended){
        const auto backup=current.string()+".before-profiles-v4";
        File saved{open(backup.c_str(),O_WRONLY|O_CREAT|O_EXCL|O_NOFOLLOW|O_CLOEXEC,0600)};
        if(saved.fd>=0){try{writeAll(saved.fd,original);}catch(...){unlink(backup.c_str());throw;}}else if(errno==EEXIST){(void)read(backup);}else throw std::runtime_error("Cannot preserve original system profiles");
        if(read(current)!=original)throw std::runtime_error("System profiles changed; try again");
        auto temporary=current.string()+".XXXXXX";File output{mkstemp(temporary.data())};if(output.fd<0)throw std::runtime_error("Cannot stage system profile upgrade");
        try{std::ostringstream text;existing.save(text);writeAll(output.fd,text.str());if(rename(temporary.c_str(),current.c_str()))throw std::runtime_error("Cannot apply system profiles");}catch(...){unlink(temporary.c_str());throw;}
    }
    result.append_attribute("added")=added;result.append_attribute("extended")=extended;
}
