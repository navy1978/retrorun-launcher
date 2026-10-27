#include "config/ESSystemsParser.h"
#include "SystemProfiles.h"
#include "library/GameLibrary.h"
#include "library/RecentGames.h"
#include <pugixml.hpp>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <iostream>
#include <map>
#include <set>
#include <algorithm>
#include <charconv>
#include <fcntl.h>
#include <unistd.h>
namespace fs=std::filesystem;
namespace {
std::string lower(std::string text){for(auto& c:text)if(c>='A' && c<='Z')c=char(c-'A'+'a');return text;}
std::string identity(const fs::path& systems){
    if(!fs::is_regular_file(systems) || fs::file_size(systems)>4*1024*1024)throw std::runtime_error("Invalid system configuration");
    std::ifstream input(systems,std::ios::binary);std::ostringstream text;text<<input.rdbuf();
    const auto bytes=fs::absolute(systems).lexically_normal().string()+"\n"+text.str();
    std::uint64_t hash=14695981039346656037ULL;for(unsigned char c:bytes){hash^=c;hash*=1099511628211ULL;}
    return std::to_string(hash);
}
void atomicSave(const pugi::xml_document& doc,const fs::path& file){
    fs::create_directories(file.parent_path());std::string tmp=file.string()+".XXXXXX";int fd=mkstemp(tmp.data());
    if(fd<0)throw std::runtime_error("Cannot create library index");
    try{
        std::ostringstream output;doc.save(output,"",pugi::format_raw);const auto bytes=output.str();
        if(bytes.size()>16*1024*1024)throw std::runtime_error("Library search index limit reached");
        std::size_t used=0;while(used<bytes.size()){
            auto n=write(fd,bytes.data()+used,bytes.size()-used);if(n<0 && errno==EINTR)continue;
            if(n<=0)throw std::runtime_error("Cannot write library index");used+=static_cast<std::size_t>(n);
        }
        if(fsync(fd))throw std::runtime_error("Cannot sync library index");close(fd);fd=-1;
        if(rename(tmp.c_str(),file.c_str()))throw std::runtime_error("Cannot replace library index");
    }catch(...){if(fd>=0)close(fd);unlink(tmp.c_str());throw;}
}
}
int main(int argc,char** argv){
    pugi::xml_document reply;auto output=reply.append_child("libraryResults");output.append_attribute("version")=1;
    try{
        std::map<std::string,std::string> args;for(int i=1;i<argc;i+=2){if(i+1>=argc || !args.emplace(argv[i],argv[i+1]).second || args[argv[i]].size()>8192)throw std::runtime_error("Invalid library request");}
        const std::set<std::string> allowed{"--operation","--systems","--cache","--query","--refresh","--activity","--system","--rom","--launched","--seconds","--outcome","--config","--baseline"};
        for(const auto& pair:args)if(!allowed.count(pair.first))throw std::runtime_error("Invalid library request");
        if(args["--operation"]=="upgrade-systems"){upgradeSystemProfiles(output,args.at("--systems"),args.at("--config"),args.at("--baseline"));reply.save(std::cout,"",pugi::format_raw);return 0;}
        if(args["--operation"]=="remove-recent" || args["--operation"]=="clear-recent"){
            const auto removed=RecentGames::remove(args.at("--activity"),args["--system"],args["--rom"],args["--operation"]=="clear-recent");
            output.append_attribute("removed")=static_cast<unsigned long long>(removed);reply.save(std::cout,"",pugi::format_raw);return 0;
        }
        if(args["--operation"]=="stage"){
            const auto& text=args.at("--launched");std::uint64_t when=0;
            const auto parsed=std::from_chars(text.data(),text.data()+text.size(),when);
            if(parsed.ec!=std::errc{} || parsed.ptr!=text.data()+text.size() || !when)throw std::runtime_error("Invalid activity timestamp");
            const auto file=fs::absolute(args.at("--activity"));
            const auto pending=RecentGames::stage(file,args.at("--system"),args.at("--rom"),when);
            output.append_attribute("pending")=pending.c_str();
            reply.save(std::cout,"",pugi::format_raw);return 0;
        }
        if(args["--operation"]=="finish" || args["--operation"]=="record-finish"){
            const auto number=[&](const char* key){const auto& text=args.at(key);std::uint64_t value=0;const auto parsed=std::from_chars(text.data(),text.data()+text.size(),value);if(parsed.ec!=std::errc{} || parsed.ptr!=text.data()+text.size() || text.empty())throw std::runtime_error("Invalid activity number");return value;};
            if(args["--operation"]=="record-finish"){
                // Validate completion before changing the existing history.
                if(number("--seconds")>31ULL*24*60*60 || (args["--outcome"]!="clean" && args["--outcome"]!="crash" && args["--outcome"]!="error" && args["--outcome"]!="interrupted"))throw std::runtime_error("Invalid activity completion");
                auto pending=RecentGames::stage(args.at("--activity"),args.at("--system"),args.at("--rom"),number("--launched"));
                fs::rename(pending,args.at("--activity"));
            }
            const bool changed=RecentGames::complete(args.at("--activity"),args.at("--system"),args.at("--rom"),
                number("--launched"),number("--seconds"),args.at("--outcome"));
            output.append_attribute("updated")=changed;
            reply.save(std::cout,"",pugi::format_raw);return 0;
        }
        if(args["--operation"]!="search" || args["--systems"].empty() || args["--cache"].empty() || args["--query"].size()>128)throw std::runtime_error("Invalid search request");
        const auto systems=fs::absolute(args["--systems"]),cache=fs::absolute(args["--cache"]);
        const auto revision=identity(systems);const auto index=cache/("search-"+revision+".xml");
        pugi::xml_document document;bool cached=false;
        std::error_code error;
        if(args["--refresh"]!="true" && fs::is_regular_file(fs::symlink_status(index,error)) && !error && fs::file_size(index)<=16*1024*1024 && document.load_file(index.c_str())){
            auto root=document.child("searchIndex");cached=std::string(root.attribute("version").value())=="1" && revision==root.attribute("revision").value();
        }
        if(!cached){
            document.reset();auto root=document.append_child("searchIndex");root.append_attribute("version")=1;root.append_attribute("revision")=revision.c_str();
            GameLibrary library;library.setCacheDirectory(cache);std::size_t count=0,bytes=0;
            for(const auto& system:ESSystemsParser().parse(systems.string())){
                const auto games=library.games(system,systems.parent_path());
                for(const auto& game:*games){
                    bytes+=game.name.size()+game.path.size()+system.name.size()+system.fullName.size()+160;
                    if(++count>50000 || bytes>12*1024*1024)throw std::runtime_error("Library search index limit reached");
                    auto item=root.append_child("game");item.append_attribute("system")=system.name.c_str();item.append_attribute("systemName")=system.fullName.c_str();
                    item.append_attribute("title")=game.name.c_str();item.append_attribute("path")=game.path.c_str();
                }
            }
            atomicSave(document,index);
            // Configuration revisions replace this disposable index; do not
            // grow a new copy indefinitely after each settings/config edit.
            for(const auto& file:fs::directory_iterator(cache))if(file.path()!=index && file.path().filename().string().rfind("search-",0)==0 && file.path().extension()==".xml")fs::remove(file.path(),error);
        }
        std::vector<std::string> terms;std::istringstream input(lower(args["--query"]));std::string term;
        while(input>>term)terms.push_back(term);
        std::size_t total=0,shown=0;
        for(auto game:document.child("searchIndex").children("game")){
            const auto title=lower(game.attribute("title").value());
            if(!std::all_of(terms.begin(),terms.end(),[&](const std::string& t){return title.find(t)!=std::string::npos;}))continue;
            ++total;if(shown>=100)continue;
            const std::string path=game.attribute("path").value(),name=game.attribute("title").value(),id=game.attribute("system").value();
            if(path.size()>4096 || name.size()>4096 || id.size()>128)continue;
            output.append_copy(game);++shown;
        }
        output.append_attribute("total")=static_cast<unsigned long long>(total);output.append_attribute("shown")=static_cast<unsigned long long>(shown);output.append_attribute("cached")=cached;
        reply.save(std::cout,"",pugi::format_raw);return 0;
    }catch(const std::exception& error){reply.reset();auto node=reply.append_child("libraryResults");node.append_attribute("error")=error.what();reply.save(std::cout,"",pugi::format_raw);return 1;}
}
