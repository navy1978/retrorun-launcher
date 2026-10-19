#include "LauncherSettings.h"
#include "i18n/Messages.h"
#include <algorithm>
#include <pugixml.hpp>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unistd.h>

namespace {
bool read(pugi::xml_document& document, const std::filesystem::path& path)
{
    if (!std::filesystem::exists(path)) return false;
    if (std::filesystem::file_size(path)>65536 || !document.load_file(path.c_str()) ||
        !document.child("launcher")) throw std::runtime_error("Invalid launcher settings XML");
    return true;
}
}

LauncherSettings LauncherSettings::load(const std::filesystem::path& path, bool defaultAnimations)
{
    LauncherSettings settings{defaultAnimations};
    pugi::xml_document document;
    if (read(document,path)) {
        const std::string language=document.child("launcher").child("language").child_value();
        if (std::any_of(Messages::languages().begin(),Messages::languages().end(),[&](const Messages::Language& value){
            return language==value.id;
        })) settings.language=language;
        const auto value=document.child("launcher").child("systemAnimations");
        if (value) {
            const std::string text=value.child_value();
            if (text=="true" || text=="1") settings.systemAnimations=true;
            else if (text=="false" || text=="0") settings.systemAnimations=false;
            else throw std::runtime_error("Invalid systemAnimations setting");
        }
    }
    return settings;
}

void LauncherSettings::save(const std::filesystem::path& path) const
{
    if (std::none_of(Messages::languages().begin(),Messages::languages().end(),[&](const Messages::Language& value){
        return language==value.id;
    })) throw std::runtime_error("Unsupported launcher language");
    pugi::xml_document document;
    if (!read(document,path)) document.append_child("launcher");
    auto root=document.child("launcher");
    auto value=root.child("systemAnimations");
    if (!value) value=root.append_child("systemAnimations");
    value.text().set(systemAnimations);
    auto locale=root.child("language");
    if (!locale) locale=root.append_child("language");
    locale.text().set(language.c_str());
    std::ostringstream output;document.save(output,"  ");
    const auto bytes=output.str();
    if (!path.parent_path().empty()) std::filesystem::create_directories(path.parent_path());
    std::string name=path.string()+".XXXXXX";
    const int fd=mkstemp(name.data());
    if (fd<0) throw std::runtime_error("Cannot create launcher settings file");
    struct Temporary {
        int fd; const std::string& name;
        ~Temporary() { if (fd>=0) close(fd); unlink(name.c_str()); }
    } temporary{fd,name};
    std::size_t offset=0;
    while (offset<bytes.size()) {
        const auto count=write(fd,bytes.data()+offset,bytes.size()-offset);
        if (count<0 && errno==EINTR) continue;
        if (count<=0) throw std::runtime_error("Cannot write launcher settings");
        offset+=static_cast<std::size_t>(count);
    }
    if (fsync(fd)!=0) throw std::runtime_error("Cannot sync launcher settings");
    const int closed=close(fd);temporary.fd=-1;
    if (closed!=0 || rename(name.c_str(),path.c_str())!=0)
        throw std::runtime_error("Cannot replace launcher settings");
}
