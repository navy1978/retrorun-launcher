#include "FavoriteStore.h"
#include <pugixml.hpp>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <sstream>
#include <stdexcept>
#include <unistd.h>

void FavoriteStore::load(const std::filesystem::path& file)
{
    decltype(overrides_) values;
    if (std::filesystem::exists(file)) {
        pugi::xml_document doc;
        if (std::filesystem::file_size(file)>1024*1024 || !doc.load_file(file.c_str()) || !doc.child("favorites"))
            throw std::runtime_error("Invalid favorites file");
        for (auto node:doc.child("favorites").children("game")) {
            const std::string system=node.attribute("system").value(), path=node.attribute("path").value();
            const std::string enabled=node.attribute("enabled").value();
            if (values.size()>=4096 || system.empty() || path.empty() || (enabled!="true" && enabled!="false") ||
                !values.emplace(Key{system,path},enabled=="true").second)
                throw std::runtime_error("Invalid favorite entry");
        }
    }
    overrides_=std::move(values); file_=file;
}

bool FavoriteStore::isFavorite(const std::string& system,const Game& game) const
{
    const auto value=overrides_.find(std::pair<std::string_view,std::string_view>{system,game.path});
    return value==overrides_.end()?game.favorite:value->second;
}

void FavoriteStore::toggle(const std::string& system,const Game& game)
{
    if (file_.empty() || system.empty() || game.path.empty()) throw std::runtime_error("Favorites unavailable");
    auto candidate=overrides_;
    candidate[{system,game.path}]=!isFavorite(system,game);
    if (candidate.size()>4096) throw std::runtime_error("Too many favorite overrides");
    pugi::xml_document doc;auto root=doc.append_child("favorites");
    for (const auto& item:candidate) {
        auto node=root.append_child("game");
        node.append_attribute("system")=item.first.first.c_str();
        node.append_attribute("path")=item.first.second.c_str();
        node.append_attribute("enabled")=item.second;
    }
    std::ostringstream output;doc.save(output,"  "); const auto bytes=output.str();
    if (bytes.size()>1024*1024) throw std::runtime_error("Favorites file too large");
    if (!file_.parent_path().empty()) std::filesystem::create_directories(file_.parent_path());
    std::string name=file_.string()+".XXXXXX";
    const int fd=mkstemp(name.data());
    if (fd<0) throw std::runtime_error("Cannot create favorites file");
    struct Temporary { int fd; const std::string& name;
        ~Temporary(){if(fd>=0)close(fd);unlink(name.c_str());}
    } temporary{fd,name};
    std::size_t offset=0;
    while (offset<bytes.size()) {
        const auto count=write(fd,bytes.data()+offset,bytes.size()-offset);
        if (count<0 && errno==EINTR) continue;
        if (count<=0) throw std::runtime_error("Cannot write favorites");
        offset+=static_cast<std::size_t>(count);
    }
    if (fsync(fd)!=0) throw std::runtime_error("Cannot sync favorites");
    const int closed=close(fd);temporary.fd=-1;
    if (closed!=0 || rename(name.c_str(),file_.c_str())!=0) throw std::runtime_error("Cannot replace favorites");
    overrides_.swap(candidate);
}
