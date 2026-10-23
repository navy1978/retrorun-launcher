#include "CoreUpdates.h"
#include <curl/curl.h>
#include <openssl/evp.h>
#include <filesystem>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <memory>
#include <algorithm>
#include <stdexcept>
#include <array>
#include <vector>
#include <cstdint>
#include <fcntl.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <dlfcn.h>
#include <signal.h>
#include <cstdlib>
namespace core_updates {
namespace {
namespace fs=std::filesystem;
struct Fd{int value;explicit Fd(int fd):value(fd){}~Fd(){if(value>=0)close(value);}};
bool cleanName(const std::string& name){return !name.empty() && name.size()<256 && name!="." && name!=".." && name.find_first_not_of("ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789_.-")==std::string::npos;}
fs::path resolve(const char* value,const fs::path& base){fs::path path(value);return fs::absolute(path.is_relative()?base/path:path).lexically_normal();}
void boundedXml(pugi::xml_document& document,const fs::path& path,std::size_t limit){
    Fd file(open(path.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK));struct stat info{};
    if(file.value<0 || fstat(file.value,&info) || !S_ISREG(info.st_mode) || info.st_size<0 || static_cast<std::uint64_t>(info.st_size)>limit)throw std::runtime_error("Invalid core update configuration");
    std::string text;char buffer[4096];ssize_t n;
    while((n=read(file.value,buffer,sizeof(buffer)))>0){text.append(buffer,n);if(text.size()>limit)throw std::runtime_error("Core update configuration too large");}
    if(n<0 || !document.load_buffer(text.data(),text.size()))throw std::runtime_error("Cannot read core update configuration");
}
std::string digest(const fs::path& path){
    Fd file(open(path.c_str(),O_RDONLY|O_CLOEXEC|O_NOFOLLOW|O_NONBLOCK));struct stat info{};
    if(file.value<0 || fstat(file.value,&info) || !S_ISREG(info.st_mode) || info.st_size<=0 || info.st_size>256*1024*1024)throw std::runtime_error("Invalid core file");
    std::unique_ptr<EVP_MD_CTX,decltype(&EVP_MD_CTX_free)> context(EVP_MD_CTX_new(),EVP_MD_CTX_free);
    if(!context || EVP_DigestInit_ex(context.get(),EVP_sha256(),nullptr)!=1)throw std::runtime_error("Cannot initialize core checksum");
    std::array<char,65536> buffer{};ssize_t n;
    while((n=read(file.value,buffer.data(),buffer.size()))>0)if(EVP_DigestUpdate(context.get(),buffer.data(),n)!=1)throw std::runtime_error("Cannot hash core");
    if(n<0)throw std::runtime_error("Cannot read core");unsigned char hash[32];unsigned length=0;
    if(EVP_DigestFinal_ex(context.get(),hash,&length)!=1 || length!=32)throw std::runtime_error("Cannot finish core checksum");
    std::ostringstream output;for(unsigned char c:hash)output<<std::hex<<std::setw(2)<<std::setfill('0')<<unsigned(c);return output.str();
}
struct Download{int fd;std::size_t bytes=0;};
std::size_t receive(char* data,std::size_t size,std::size_t count,void* raw){
    auto& transfer=*static_cast<Download*>(raw);if(size && count>(256*1024*1024-transfer.bytes)/size)return 0;
    const auto bytes=size*count;std::size_t used=0;
    while(used<bytes){const auto written=write(transfer.fd,data+used,bytes-used);if(written<0 && errno==EINTR)continue;if(written<=0)return 0;used+=written;}
    transfer.bytes+=bytes;return bytes;
}
void probe(const fs::path& path){
    Fd input(open(path.c_str(),O_RDONLY|O_NOFOLLOW|O_CLOEXEC));unsigned char header[20]{};
    if(input.value<0 || read(input.value,header,sizeof(header))!=sizeof(header) || header[0]!=0x7f || header[1]!='E' || header[2]!='L' || header[3]!='F' || header[4]!=2 || header[5]!=1 || header[16]!=3 || header[17]!=0)throw std::runtime_error("Update is not a compatible 64-bit Linux core");
#if defined(__aarch64__)
    constexpr unsigned machine=183;
#elif defined(__x86_64__)
    constexpr unsigned machine=62;
#else
    throw std::runtime_error("Core updates are unsupported on this architecture");
    constexpr unsigned machine=0;
#endif
    if((unsigned(header[19])<<8|header[18])!=machine)throw std::runtime_error("Core architecture does not match this device");
    const auto child=fork();if(child<0)throw std::runtime_error("Cannot validate core");
    if(child==0){
        alarm(5);const int silent=open("/dev/null",O_WRONLY);if(silent>=0){dup2(silent,STDOUT_FILENO);dup2(silent,STDERR_FILENO);close(silent);}
        void* core=dlopen(path.c_str(),RTLD_NOW|RTLD_LOCAL);if(!core)_exit(1);
        const char* symbols[]={"retro_api_version","retro_get_system_info","retro_set_environment","retro_init","retro_deinit","retro_load_game","retro_unload_game","retro_run","retro_set_video_refresh","retro_set_audio_sample","retro_set_audio_sample_batch","retro_set_input_poll","retro_set_input_state","retro_get_system_av_info","retro_set_controller_port_device","retro_reset","retro_serialize_size","retro_serialize","retro_unserialize","retro_cheat_reset","retro_cheat_set","retro_load_game_special","retro_get_region","retro_get_memory_data","retro_get_memory_size"};
        for(const auto* symbol:symbols)if(!dlsym(core,symbol))_exit(2);
        auto version=reinterpret_cast<unsigned(*)()>(dlsym(core,"retro_api_version"));if(version()!=1)_exit(3);dlclose(core);_exit(0);
    }
    int status=0;while(waitpid(child,&status,0)<0)if(errno!=EINTR)throw std::runtime_error("Cannot wait for core validation");
    if(!WIFEXITED(status) || WEXITSTATUS(status)!=0)throw std::runtime_error("Core failed dependency or libretro API validation");
}
void regularOrMissing(const fs::path& path){std::error_code error;auto status=fs::symlink_status(path,error);if(status.type()==fs::file_type::not_found)return;if(error || !fs::is_regular_file(status))throw std::runtime_error("Core destination is not a regular file");}
std::string stageStablePreferences(const fs::path& path,const std::string& name,pugi::xml_node systems,const fs::path& base,const fs::path& user,bool stableFallback=true){
    regularOrMissing(path);if(!fs::exists(path))return {};
    pugi::xml_document preferences;boundedXml(preferences,path,1024*1024);auto root=preferences.child("retroRunProfiles");
    if(std::string(root.attribute("version").value())!="1")throw std::runtime_error("Invalid core preference schema");
    bool changed=false;
    for(auto choice:root.children()){
        if(name!=choice.attribute("core").value())continue;
        if(stableFallback?std::string(choice.attribute("source").value())!="user":(std::string(choice.attribute("source").value())!="system" || name!=choice.attribute("stableFallback").value()))continue;
        for(auto system:systems.children("system")){
            if(std::string(system.child_value("name"))!=choice.attribute("system").value())continue;
            auto launch=system.child("retrorun");const auto writable=resolve(launch.child("userCores")?launch.child_value("userCores"):"/storage/cores",base);
            if(writable!=user)continue;
            const auto stable=resolve(launch.child("systemCores")?launch.child_value("systemCores"):"/system/cores",base);
            if(stableFallback && !fs::is_regular_file(stable/name))throw std::runtime_error("Another system using this core has no stable counterpart");
            choice.attribute("source")=stableFallback?"system":"user";
            choice.remove_attribute("stableFallback");if(stableFallback)choice.append_attribute("stableFallback")=name.c_str();changed=true;break;
        }
    }
    if(!changed)return {};
    auto temporary=path.string()+".XXXXXX";Fd output(mkstemp(temporary.data()));if(output.value<0)throw std::runtime_error("Cannot stage stable core selection");
    try{std::ostringstream text;preferences.save(text);const auto bytes=text.str();std::size_t used=0;
        while(used<bytes.size()){const auto count=write(output.value,bytes.data()+used,bytes.size()-used);if(count<0 && errno==EINTR)continue;if(count<=0)throw std::runtime_error("Cannot save stable core selection");used+=count;}
        if(fsync(output.value))throw std::runtime_error("Cannot sync stable core selection");
    }catch(...){unlink(temporary.c_str());throw;}
    return temporary;
}

}
void handle(pugi::xml_node result,const std::map<std::string,std::string>& args){
    const auto operation=args.at("--operation");const auto config=fs::absolute(args.at("--systems"));pugi::xml_document systems;boundedXml(systems,config,4*1024*1024);
    pugi::xml_document updates;const auto manifest=fs::path(args.at("--manifest"));
    if(fs::exists(manifest)){boundedXml(updates,manifest,256*1024);if(std::string(updates.child("coreUpdates").attribute("version").value())!="1")throw std::runtime_error("Unsupported core update manifest");}
    const auto requestedSystem=args.count("--system")?args.at("--system"):"",requestedCore=args.count("--core")?args.at("--core"):"";
    for(auto system:systems.child("systemList").children("system")){
        const std::string id=system.child_value("name");auto launch=system.child("retrorun");if(!launch)continue;
        auto stable=resolve(launch.child("systemCores")?launch.child_value("systemCores"):"/system/cores",config.parent_path());
        auto user=resolve(launch.child("userCores")?launch.child_value("userCores"):"/storage/cores",config.parent_path());
        std::vector<std::string> names{launch.child_value("core")};for(auto core:launch.child("cores").children("core"))names.emplace_back(core.child_value());
        std::sort(names.begin(),names.end());names.erase(std::unique(names.begin(),names.end()),names.end());
        for(const auto& name:names){
            if(!cleanName(name))continue;
            const auto installed=user/name,previous=user/(name+".previous"),receipt=user/(name+".provenance.xml"),previousReceipt=user/(name+".previous.provenance.xml");
            pugi::xml_node update;unsigned matches=0;
            for(auto item:updates.child("coreUpdates").children("core"))if(id==item.attribute("system").value() && name==item.attribute("file").value()){update=item;++matches;}
            if(matches>1)throw std::runtime_error("Duplicate core update manifest entry");
            if(operation=="cores-status"){
                auto item=result.append_child("core");item.append_attribute("system")=id.c_str();item.append_attribute("systemName")=system.child_value("fullname");item.append_attribute("file")=name.c_str();item.append_attribute("stable")=fs::is_regular_file(stable/name);item.append_attribute("override")=fs::is_regular_file(installed);item.append_attribute("rollback")=fs::is_regular_file(previous);item.append_attribute("update")=bool(update);item.append_attribute("version")=update.attribute("version").value();
                if(fs::is_regular_file(installed) && fs::is_regular_file(receipt)){pugi::xml_document source;boundedXml(source,receipt,8192);item.append_attribute("installedVersion")=source.child("coreProvenance").attribute("version").value();}
                continue;
            }
            if(id!=requestedSystem || name!=requestedCore)continue;
            if(user==user.root_path() || user==stable || (!user.lexically_relative(stable).empty() && *user.lexically_relative(stable).begin()!=".."))throw std::runtime_error("Writable core storage must be separate from stable cores");
            fs::create_directories(user);if(fs::canonical(user)!=user)throw std::runtime_error("Core storage must not contain symbolic links");
            Fd lock(open((user/".updates.lock").c_str(),O_CREAT|O_RDWR|O_CLOEXEC|O_NOFOLLOW,0600));struct flock request{};request.l_type=F_WRLCK;request.l_whence=SEEK_SET;
            if(lock.value<0 || fcntl(lock.value,F_SETLK,&request))throw std::runtime_error("Another core update is running");
            regularOrMissing(installed);regularOrMissing(previous);regularOrMissing(receipt);regularOrMissing(previousReceipt);
            const auto preserveReceipt=[&]{
                if(fs::exists(previousReceipt) && unlink(previousReceipt.c_str()))throw std::runtime_error("Cannot replace previous core provenance");
                if(fs::exists(receipt) && link(receipt.c_str(),previousReceipt.c_str()))throw std::runtime_error("Cannot preserve core provenance");
            };
            if(operation=="cores-restore"){
                if(!fs::is_regular_file(stable/name))throw std::runtime_error("No stable core is available");
                const auto preferences=args.count("--preferences")?fs::path(args.at("--preferences")):config.parent_path()/"retrorun-profiles.xml";
                Fd preferenceLock(open((preferences.string()+".lock").c_str(),O_CREAT|O_RDWR|O_NOFOLLOW|O_CLOEXEC,0600));
                if(preferenceLock.value<0 || fcntl(preferenceLock.value,F_SETLK,&request))throw std::runtime_error("Core preferences are busy");
                const auto staged=stageStablePreferences(preferences,name,systems.child("systemList"),config.parent_path(),user);
                bool moved=false;
                try{
                    if(fs::exists(installed)){preserveReceipt();if(rename(installed.c_str(),previous.c_str()))throw std::runtime_error("Cannot preserve user core");moved=true;}
                    if(!staged.empty() && rename(staged.c_str(),preferences.c_str()))throw std::runtime_error("Cannot apply stable core selection");
                }catch(...){if(!staged.empty())unlink(staged.c_str());if(moved)rename(previous.c_str(),installed.c_str());throw;}
                unlink(receipt.c_str());result.append_attribute("restored")=true;return;
            }
            if(operation=="cores-rollback"){
                if(!fs::is_regular_file(previous))throw std::runtime_error("No previous core is available");probe(previous);
                const auto preferences=args.count("--preferences")?fs::path(args.at("--preferences")):config.parent_path()/"retrorun-profiles.xml";
                Fd preferenceLock(open((preferences.string()+".lock").c_str(),O_CREAT|O_RDWR|O_NOFOLLOW|O_CLOEXEC,0600));
                if(preferenceLock.value<0 || fcntl(preferenceLock.value,F_SETLK,&request))throw std::runtime_error("Core preferences are busy");
                const auto staged=stageStablePreferences(preferences,name,systems.child("systemList"),config.parent_path(),user,false);
                if(rename(previous.c_str(),installed.c_str())){if(!staged.empty())unlink(staged.c_str());throw std::runtime_error("Cannot restore previous core");}
                if(!staged.empty() && rename(staged.c_str(),preferences.c_str())){unlink(staged.c_str());result.append_attribute("warning")="Core restored; select the user override to activate it";}
                if(fs::exists(previousReceipt)){if(rename(previousReceipt.c_str(),receipt.c_str())){unlink(receipt.c_str());result.append_attribute("warning")="Core restored, provenance unavailable";}}
                else unlink(receipt.c_str());result.append_attribute("restored")=true;return;
            }
            if(operation!="cores-install" || !update)throw std::runtime_error("No configured update for this core");
            const std::string url=update.attribute("url").value(),hash=update.attribute("sha256").value(),version=update.attribute("version").value();
            if(url.rfind("https://",0)!=0 || url.size()>2048 || url.find('@')!=std::string::npos || hash.size()!=64 || hash.find_first_not_of("0123456789abcdef")!=std::string::npos || version.empty() || version.size()>128)throw std::runtime_error("Core update requires HTTPS, version and SHA-256");
            auto temporary=(user/".update-XXXXXX").string();std::string stagedReceipt;Fd file(mkstemp(temporary.data()));if(file.value<0)throw std::runtime_error("Cannot stage core update");
            try{
                std::unique_ptr<CURL,decltype(&curl_easy_cleanup)> curl(curl_easy_init(),curl_easy_cleanup);if(!curl)throw std::runtime_error("Download service unavailable");
                Download transfer{file.value};
                if(const char* authority=std::getenv("SSL_CERT_FILE"))if(*authority)curl_easy_setopt(curl.get(),CURLOPT_CAINFO,authority);
                curl_easy_setopt(curl.get(),CURLOPT_URL,url.c_str());curl_easy_setopt(curl.get(),CURLOPT_PROTOCOLS,CURLPROTO_HTTPS);curl_easy_setopt(curl.get(),CURLOPT_REDIR_PROTOCOLS,CURLPROTO_HTTPS);curl_easy_setopt(curl.get(),CURLOPT_FOLLOWLOCATION,1L);curl_easy_setopt(curl.get(),CURLOPT_MAXREDIRS,3L);curl_easy_setopt(curl.get(),CURLOPT_CONNECTTIMEOUT,15L);curl_easy_setopt(curl.get(),CURLOPT_TIMEOUT,300L);curl_easy_setopt(curl.get(),CURLOPT_FAILONERROR,1L);curl_easy_setopt(curl.get(),CURLOPT_WRITEFUNCTION,receive);curl_easy_setopt(curl.get(),CURLOPT_WRITEDATA,&transfer);curl_easy_setopt(curl.get(),CURLOPT_USERAGENT,"RetroRunOS-core-manager/0.1");
                if(curl_easy_perform(curl.get())!=CURLE_OK || fsync(file.value))throw std::runtime_error("Core download failed; installed core kept");
                if(digest(temporary)!=hash)throw std::runtime_error("Core checksum mismatch; installed core kept");probe(temporary);
                pugi::xml_document provenance;auto node=provenance.append_child("coreProvenance");node.append_attribute("version")=version.c_str();node.append_attribute("url")=url.c_str();node.append_attribute("sha256")=hash.c_str();
                stagedReceipt=receipt.string()+".XXXXXX";Fd meta(mkstemp(stagedReceipt.data()));if(meta.value<0){stagedReceipt.clear();throw std::runtime_error("Cannot stage core provenance");}
                std::ostringstream output;provenance.save(output);const auto text=output.str();std::size_t written=0;
                while(written<text.size()){const auto n=write(meta.value,text.data()+written,text.size()-written);if(n<0 && errno==EINTR)continue;if(n<=0)throw std::runtime_error("Cannot save core provenance");written+=n;}
                if(fsync(meta.value))throw std::runtime_error("Cannot sync core provenance");
                const bool hadInstalled=fs::exists(installed);
                if(hadInstalled){
                    // Keep the active inode until both staged files are ready.
                    preserveReceipt();
                    if(fs::exists(previous) && unlink(previous.c_str()))throw std::runtime_error("Cannot replace previous core backup");
                    if(link(installed.c_str(),previous.c_str()))throw std::runtime_error("Cannot preserve previous core");
                }
                if(rename(temporary.c_str(),installed.c_str()))throw std::runtime_error("Cannot apply core update");
                if(rename(stagedReceipt.c_str(),receipt.c_str())){
                    if(hadInstalled)rename(previous.c_str(),installed.c_str());else unlink(installed.c_str());
                    throw std::runtime_error("Cannot apply core provenance; update rolled back");
                }
                Fd directory(open(user.c_str(),O_RDONLY|O_DIRECTORY|O_CLOEXEC));if(directory.value>=0)fsync(directory.value);
                result.append_attribute("installed")=true;result.append_attribute("version")=version.c_str();
            }catch(...){unlink(temporary.c_str());if(!stagedReceipt.empty())unlink(stagedReceipt.c_str());throw;}
            return;
        }
    }
    if(operation!="cores-status")throw std::runtime_error("Core is not declared compatible with this system");
}
}
