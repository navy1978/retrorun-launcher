#include <pugixml.hpp>
#include <filesystem>
#include <map>
#include <algorithm>
#include <set>
#include <sstream>
#include <iostream>
#include <stdexcept>
#include <cstdlib>
#include <cerrno>
#include <cstdint>
#include <sys/stat.h>
#include <fcntl.h>
#include <unistd.h>
#include "RuntimeProfiles.h"
#include "StateCatalog.h"
#include "config/ESSystemsParser.h"
#include "launch/GameLauncher.h"
#include "launch/FirmwareCheck.h"
#include "launch/StateIdentity.h"

namespace fs=std::filesystem;
namespace {
constexpr std::uintmax_t maxPreferences=1024*1024;
struct File {
    int fd=-1;
    explicit File(int value):fd(value){}
    ~File(){if(fd>=0)close(fd);}
};
fs::path resolve(const std::string& value,const fs::path& base){
    fs::path path=value;
    if(value.rfind("~/",0)==0){const char* home=std::getenv("HOME");if(!home)throw std::runtime_error("HOME unavailable");path=fs::path(home)/value.substr(2);}
    return fs::absolute(path.is_relative()?base/path:path).lexically_normal();
}
bool coreName(const std::string& name){return !name.empty() && name.size()<256 && name!="." && name!=".." && name.find_first_of("/\\\n\r")==std::string::npos;}
std::string coreLabel(std::string name){
    const std::string suffix="_libretro.so";
    if(name.size()>suffix.size() && name.compare(name.size()-suffix.size(),suffix.size(),suffix)==0)name.resize(name.size()-suffix.size());
    for(auto& c:name)if(c=='_')c=' ';
    return name;
}
void loadPreferences(pugi::xml_document& doc,const fs::path& path){
    std::error_code ec;
    const auto status=fs::symlink_status(path,ec);
    if(ec==std::errc::no_such_file_or_directory || status.type()==fs::file_type::not_found){doc.append_child("retroRunProfiles").append_attribute("version")="1";return;}
    if(ec || !fs::is_regular_file(status) || fs::file_size(path)>maxPreferences)throw std::runtime_error("Invalid core preferences file");
    if(!doc.load_file(path.c_str()) || std::string(doc.child("retroRunProfiles").attribute("version").value())!="1")throw std::runtime_error("Invalid core preferences schema");
}
void savePreferences(const pugi::xml_document& doc,const fs::path& path){
    std::ostringstream output;doc.save(output);const auto text=output.str();
    if(text.size()>maxPreferences)throw std::runtime_error("Core preferences limit reached");
    std::string temporary=path.string()+".XXXXXX";
    File file(mkstemp(temporary.data()));if(file.fd<0)throw std::runtime_error("Cannot create core preferences");
    try{
        std::size_t done=0;
        while(done<text.size()){
            const auto n=write(file.fd,text.data()+done,text.size()-done);
            if(n<0 && errno==EINTR)continue;
            if(n<=0)throw std::runtime_error("Cannot write core preferences");
            done+=static_cast<std::size_t>(n);
        }
        if(fsync(file.fd)!=0)throw std::runtime_error("Cannot sync core preferences");
        if(rename(temporary.c_str(),path.c_str())!=0)throw std::runtime_error("Cannot replace core preferences");
    }catch(...){unlink(temporary.c_str());throw;}
}
}

int main(int argc,char** argv){
    pugi::xml_document reply;auto output=reply.append_child("coreSelection");
    try{
        std::map<std::string,std::string> args;
        for(int i=1;i<argc;i+=2){
            if(i+1>=argc || !args.emplace(argv[i],argv[i+1]).second)throw std::runtime_error("Invalid core service arguments");
        }
        const std::set<std::string> allowed{"--scope","--operation","--systems","--preferences","--system","--rom","--core","--source","--key","--value","--resume-slot","--firmware-ack","--resume-state"};
        for(const auto& [key,value]:args)if(!allowed.count(key) || value.size()>8192)throw std::runtime_error("Invalid core service argument");
        for(const auto* key:{"--operation","--systems","--preferences"})if(args[key].empty())throw std::runtime_error("Missing core service argument");
        const auto operation=args["--operation"];
        if(operation!="list-global" && operation!="set-global" && operation!="list" && operation!="set" && operation!="resolve" && operation!="set-setting" && operation!="reset-profile" && operation!="states" && operation!="prepare")throw std::runtime_error("Unknown core service operation");
        const auto config=fs::absolute(args["--systems"]),base=config.parent_path();
        const auto preferences=fs::absolute(args["--preferences"]);
        const std::string system=args["--system"],rom=args["--rom"].empty()?"":resolve(args["--rom"],base).string();
        pugi::xml_document systems;
        if(fs::file_size(config)>4*1024*1024 || !systems.load_file(config.c_str()))throw std::runtime_error("Cannot read system configuration");
        if(operation=="list-global" || operation=="set-global"){
            if(!rom.empty() || !args["--scope"].empty() || !args["--core"].empty())throw std::runtime_error("Invalid global settings scope");
            pugi::xml_document shared;auto launch=shared.append_child("retrorun");fs::path sharedConfig;
            for(auto item:systems.child("systemList").children("system")){
                const std::string file=item.child("retrorun").child_value("config");if(file.empty())continue;
                const auto path=fs::absolute(resolve(file,base)).lexically_normal();
                if(!sharedConfig.empty() && sharedConfig!=path)throw std::runtime_error("A shared RetroRun configuration is required");sharedConfig=path;
            }
            if(!sharedConfig.empty())launch.append_child("config").text().set(sharedConfig.c_str());
            File lock(-1);
            if(operation=="set-global"){
                fs::create_directories(preferences.parent_path());lock.fd=open((preferences.string()+".lock").c_str(),O_CREAT|O_RDWR|O_CLOEXEC|O_NOFOLLOW,0600);
                if(lock.fd<0)throw std::runtime_error("Cannot lock core preferences");
                struct flock request{};request.l_type=F_WRLCK;request.l_whence=SEEK_SET;
                if(fcntl(lock.fd,F_SETLK,&request)<0)throw std::runtime_error("Core preferences are busy");
            }
            pugi::xml_document prefs;loadPreferences(prefs,preferences);auto root=prefs.child("retroRunProfiles");auto global=root.child("global");
            if(operation=="set-global"){
                if(!global)global=root.append_child("global");setRuntimeSetting(global,args["--key"],args["--value"]);
            }
            // Reuse the validated profile catalog and atomic store. A global
            // edit inherits only the shared config, never a selected game/core.
            runtimeProfile(output,launch,global,{},{global},base,false);
            for(auto setting:output.children("setting")){
                setting.attribute("origin").set_value(setting.attribute("overridden").as_bool()?"global":"configured");
                setting.child("choice").attribute("label").set_value("Default configuration");
            }
            if(operation=="set-global")savePreferences(prefs,preferences);
            output.append_attribute("ok")=true;reply.save(std::cout);return 0;
        }
        if(system.empty())throw std::runtime_error("Missing core service argument");
        pugi::xml_node selected;
        for(auto item:systems.child("systemList").children("system"))if(system==item.child_value("name")){selected=item;break;}
        const auto launch=selected.child("retrorun");
        if(!launch || !*launch.child_value("core"))throw std::runtime_error("No RetroRun core configured for this system");
        const std::string configured=launch.child_value("core");
        const auto stable=resolve(launch.child("systemCores")?launch.child_value("systemCores"):"/system/cores",base);
        const auto user=resolve(launch.child("userCores")?launch.child_value("userCores"):"/storage/cores",base);
        std::map<std::string,std::string> catalog;
        std::set<std::string> stateOnly;
        if(coreName(configured))catalog[configured]=*launch.child("core").attribute("label").value()?launch.child("core").attribute("label").value():coreLabel(configured);
        for(auto item:launch.child("cores").children("core")){
            const std::string name=item.child_value();
            if(!coreName(name))throw std::runtime_error("Invalid compatible core filename");
            if(name!=configured)catalog[name]=*item.attribute("label").value()?item.attribute("label").value():coreLabel(name);
            if(name!=configured && item.attribute("stateOnly").as_bool())stateOnly.insert(name);
        }
        if(catalog.size()>16)throw std::runtime_error("Too many compatible cores");
        auto corePath=[&](const std::string& name,const std::string& source){
            if(!catalog.count(name) || (source!="system" && source!="user"))throw std::runtime_error("Core is not declared compatible");
            const auto path=(source=="system"?stable:user)/name;
            if(!fs::is_regular_file(path))throw std::runtime_error("Selected core is unavailable; restore the default or choose an installed core");
            return path;
        };
        // Serialize read/modify/write operations. Read-only queries create no files.
        File lock(-1);
        if(operation=="set" || operation=="set-setting" || operation=="reset-profile" || (operation=="prepare" && !args["--resume-state"].empty())){
            fs::create_directories(preferences.parent_path());
            lock.fd=open((preferences.string()+".lock").c_str(),O_CREAT|O_RDWR|O_CLOEXEC|O_NOFOLLOW,0600);
            if(lock.fd<0)throw std::runtime_error("Cannot lock core preferences");
            struct flock request{};request.l_type=F_WRLCK;request.l_whence=SEEK_SET;
            if(fcntl(lock.fd,F_SETLK,&request)<0)throw std::runtime_error("Core preferences are busy");
        }
        pugi::xml_document prefs;loadPreferences(prefs,preferences);
        auto root=prefs.child("retroRunProfiles");
        auto find=[&](bool game){
            for(auto item:root.children(game?"game":"system"))
                if(system==item.attribute("system").value() && (!game || rom==item.attribute("rom").value()))return item;
            return pugi::xml_node{};
        };
        const bool game=!rom.empty();
        std::error_code executableError;auto executable=fs::read_symlink("/proc/self/exe",executableError);
        if(executableError)executable=fs::absolute(argv[0]);
        // Portable test releases keep data beside the helper. Installed OS
        // packages use prefix/share, including older writable system configs
        // that predate coreOptions. Explicit paths remain authoritative.
        const auto siblingOptions=executable.parent_path()/"core-options";
        std::error_code directoryError;
        const auto defaultOptions=fs::is_directory(siblingOptions,directoryError)?siblingOptions:
            executable.parent_path().parent_path()/"share/retrorun-core-manager/core-options";
        const auto optionsDirectory=launch.child("coreOptions")?resolve(launch.child_value("coreOptions"),base):defaultOptions;
        const auto selectedPath=[&]{
            auto choice=find(game);if(!choice.attribute("core"))choice={};
            if(!choice && game){choice=find(false);if(!choice.attribute("core"))choice={};}
            fs::path path;
            if(choice)path=corePath(choice.attribute("core").value(),choice.attribute("source").value());
            else if(!coreName(configured))path=resolve(configured,base);
            else{const auto override=user/configured;path=fs::exists(fs::symlink_status(override))?override:stable/configured;}
            if(!fs::is_regular_file(path))throw std::runtime_error("Configured core is unavailable");
            return path;
        };
        const auto ensureScope=[&]{
            auto item=find(game);
            if(!item){item=root.append_child(game?"game":"system");item.append_attribute("system")=system.c_str();if(game)item.append_attribute("rom")=rom.c_str();}
            return item;
        };
        const auto runtimeScope=args["--scope"];
        if(!runtimeScope.empty() && (operation!="set-setting" || (runtimeScope!="game" && runtimeScope!="system" && runtimeScope!="core" && runtimeScope!="global")))throw std::runtime_error("Invalid runtime settings scope");
        if(runtimeScope=="game" && !game)throw std::runtime_error("Game scope requires content");
        auto findCore=[&](const std::string& name){for(auto item:root.children("core"))if(name==item.attribute("name").value())return item;return pugi::xml_node{};};
        if(operation=="set"){
            const auto source=args["--source"],core=args["--core"];
            if(source!="default" && stateOnly.count(core))throw std::runtime_error("Archived core is available only for saved-state resume");
            if(source!="default")corePath(core,source);
            else if(!core.empty())throw std::runtime_error("Default selection must not specify a core");
            // Reset only the requested scope; favorites/metadata/activity are separate files.
            auto item=ensureScope();item.remove_attribute("core");item.remove_attribute("source");item.remove_attribute("stableFallback");
            if(source!="default"){
                item.append_attribute("core")=core.c_str();item.append_attribute("source")=source.c_str();
            }
        }else if(operation=="set-setting"){
            auto settingsCore=selectedPath();
            if(!runtimeScope.empty() && !args["--core"].empty() && args["--core"]!=settingsCore.filename().string()){
                const auto name=args["--core"];settingsCore=corePath(name,fs::exists(user/name)?"user":"system");
            }
            auto scope=(runtimeScope.empty() || runtimeScope=="game")?ensureScope():pugi::xml_node{};
            if(runtimeScope=="global"){scope=root.child("global");if(!scope)scope=root.append_child("global");}
            else if(runtimeScope=="core"){scope=findCore(settingsCore.filename().string());if(!scope){scope=root.append_child("core");scope.append_attribute("name")=settingsCore.filename().c_str();}}
            else if(runtimeScope=="system"){scope=find(false);if(!scope){scope=root.append_child("system");scope.append_attribute("system")=system.c_str();}}
            setRuntimeSetting(scope,args["--key"],args["--value"],loadCoreOptions(settingsCore,optionsDirectory));
        }else if(operation=="reset-profile"){
            while(auto item=find(game))root.remove_child(item);
        }
        auto explicitChoice=find(game);if(!explicitChoice.attribute("core"))explicitChoice={};
        auto systemChoice=find(false);if(!systemChoice.attribute("core"))systemChoice={};
        const auto effective=explicitChoice?explicitChoice:game?systemChoice:pugi::xml_node{};
        output.append_attribute("origin")=explicitChoice?(game?"game":"system"):effective?"system":"configured";
        fs::path effectiveCore;
        try{
            effectiveCore=selectedPath();
            output.append_attribute("path")=effectiveCore.c_str();
        }catch(const std::exception& error){if(operation=="resolve")throw;output.append_attribute("warning")=error.what();}
        const auto saveRoot=resolve(*launch.child_value("saveDirectory")?launch.child_value("saveDirectory"):
            *launch.child_value("workingDirectory")?launch.child_value("workingDirectory"):".",base);
        const std::string legacyCore=fs::path(*launch.child_value("legacySaveCore")?launch.child_value("legacySaveCore"):configured).filename().string();
        const bool isolate=catalog.size()>1 || launch.child("legacySaveCore");
        std::vector<StateCore> stateCores;std::vector<SavedState> savedStates;
        auto saveDirectory=saveRoot;
        const bool needsStates=operation=="states" || ((operation=="resolve" || operation=="prepare") && game);
        if(needsStates){
            if(rom.empty())throw std::runtime_error("A game is required");
            for(const auto& [name,label]:catalog)for(const auto* source:{"system","user"}){
                const auto path=(std::string(source)=="system"?stable:user)/name;
                auto identity=fs::is_regular_file(path)?loadCoreOptions(path,optionsDirectory).identity:std::string{};
                stateCores.push_back({path,name,label,source,identity});
            }
            // Legacy explicit absolute-core profiles retain their original storage.
            if(stateCores.empty() && !effectiveCore.empty())stateCores.push_back({effectiveCore,effectiveCore.filename().string(),coreLabel(effectiveCore.filename().string()),"system",{}});
            savedStates=listSavedStates(saveRoot,rom,stateCores,legacyCore,isolate);
            std::uint64_t newest=0;int recommended=0;std::string recommendedId;
            for(const auto& state:savedStates){
                auto item=output.append_child("state");item.append_attribute("slot")=state.slot;
                item.append_attribute("id")=state.id.c_str();item.append_attribute("timestamp")=static_cast<unsigned long long>(state.timestamp);
                item.append_attribute("compatibility")=state.compatibility.c_str();
                item.append_attribute("core")=state.coreName.c_str();item.append_attribute("coreLabel")=state.coreLabel.c_str();
                item.append_attribute("coreIdentity")=state.coreIdentity.c_str();
                if(!state.preview.empty())item.append_attribute("preview")=state.preview.c_str();
                if(state.compatibility=="compatible" && (recommendedId.empty() || state.timestamp>newest)){
                    recommended=state.slot;recommendedId=state.id;newest=state.timestamp;
                }
            }
            output.append_attribute("recommendedSlot")=recommended;output.append_attribute("recommendedState")=recommendedId.c_str();
            if(operation=="prepare" && !args["--resume-state"].empty()){
                const auto id=args["--resume-state"];
                auto chosen=std::find_if(savedStates.begin(),savedStates.end(),[&](const auto& state){return state.id==id;});
                if(chosen==savedStates.end() || args["--resume-slot"]!=std::to_string(chosen->slot))throw std::runtime_error("Selected save state is unavailable");
                if(chosen->compatibility=="incompatible" || chosen->corePath.empty())throw std::runtime_error("The core that created this state is unavailable or has changed");
                const auto record=rr::state_identity::read(chosen->path);const auto hash=rr::state_identity::get(record,"hash");
                if(!hash.empty() && hash!=rr::state_identity::hashFile(chosen->path))throw std::runtime_error("Save state integrity check failed");
                effectiveCore=chosen->corePath;auto pathAttribute=output.attribute("path");if(!pathAttribute)pathAttribute=output.append_attribute("path");pathAttribute=effectiveCore.c_str();
                const auto owner=std::find_if(stateCores.begin(),stateCores.end(),[&](const auto& core){return core.path==effectiveCore;});
                saveDirectory=coreSaveDirectory(saveRoot,*owner,legacyCore,isolate);
                stageSavedState(*chosen,saveDirectory);
            }else{
                const auto owner=std::find_if(stateCores.begin(),stateCores.end(),[&](const auto& core){return core.path==effectiveCore;});
                if(owner!=stateCores.end())saveDirectory=coreSaveDirectory(saveRoot,*owner,legacyCore,isolate);
            }
        }
        if(operation=="prepare" && effectiveCore.empty() && (args["--resume-slot"]!="-1" || savedStates.empty()))throw std::runtime_error("Configured core is unavailable; choose an installed core");
        auto profile=runtimeProfile((operation=="resolve" || operation=="prepare")?pugi::xml_node{}:output,launch,find(false),game?find(true):pugi::xml_node{},find(game),base,game,loadCoreOptions(effectiveCore,optionsDirectory),root.child("global"),findCore(effectiveCore.filename().string()));
        if(game && launch.child("managedSettings").text().as_bool() && !profile.basePath.empty()){
            profile.managedSettings={{"retrorun_profile_mode","managed"},{"retrorun_profile_base",profile.basePath.string()},{"retrorun_profile_helper",executable.string()},{"retrorun_profile_systems",config.string()},{"retrorun_profile_preferences",preferences.string()},{"retrorun_profile_system",system},{"retrorun_profile_rom",rom},{"retrorun_profile_core",effectiveCore.filename().string()}};
        }
        if(!profile.warning.empty()){
            auto warning=output.attribute("warning");if(!warning)warning=output.append_attribute("warning");
            warning=profile.warning.c_str();
        }
        if(operation=="set" || operation=="set-setting" || operation=="reset-profile")savePreferences(prefs,preferences);
        if(operation=="resolve" || operation=="prepare")output.append_attribute("config")=materializeProfile(profile,preferences).c_str();
        if(operation=="prepare"){
            if(rom.empty())throw std::runtime_error("A game is required");
            const auto resume=args["--resume-slot"];
            if(resume!="-1" && resume!="0" && resume!="1" && resume!="2" && resume!="3" && resume!="4")throw std::runtime_error("Invalid resume slot");
            const int slot=std::stoi(resume);
            if(slot>0 && args["--resume-state"].empty()){
                const SavedState* chosen=nullptr;
                for(const auto& state:savedStates)if(state.slot==slot && state.corePath==effectiveCore){
                    if(chosen)throw std::runtime_error("Select a specific saved state before resuming");chosen=&state;
                }
                if(!chosen)throw std::runtime_error("Selected save state is unavailable");
                if(chosen->compatibility=="incompatible")throw std::runtime_error("Save state belongs to a different core or game; choose a compatible state or start a new game");
                const auto record=rr::state_identity::read(chosen->path);const auto hash=rr::state_identity::get(record,"hash");
                if(!hash.empty() && hash!=rr::state_identity::hashFile(chosen->path))throw std::runtime_error("Save state integrity check failed");
                if(chosen->path.parent_path()!=saveDirectory)stageSavedState(*chosen,saveDirectory);
            }
            const auto acknowledged=args["--firmware-ack"];
            if(acknowledged!="true" && acknowledged!="false")throw std::runtime_error("Invalid firmware acknowledgement");
            if(slot<0 && acknowledged=="false" && output.child("state")){
                output.append_attribute("chooseState")=true;
            }else{
                const auto configuredSystems=ESSystemsParser().parse(config.string());
                auto found=std::find_if(configuredSystems.begin(),configuredSystems.end(),[&](const auto& item){return item.name==system;});
                if(found==configuredSystems.end())throw std::runtime_error("System is unavailable");
                auto effective=*found;effective.retroRun->core=effectiveCore.string();
                // Backend is frontend launch policy; cores and their options do
                // not change. A missing key preserves standalone/custom profiles.
                const auto backendKey=std::string("retrorun_runtime_backend");
                const auto overrideBackend=profile.overrides.find(backendKey),baseBackend=profile.baseValues.find(backendKey);
                const auto backend=overrideBackend!=profile.overrides.end()?overrideBackend->second:baseBackend!=profile.baseValues.end()?baseBackend->second:std::string{};
                if(!backend.empty()){
                    if(backend!="go2" && backend!="sdl2")throw std::runtime_error("Invalid runtime backend");
                    effective.retroRun->executable=(fs::path(effective.retroRun->executable).parent_path()/("retrorun-"+backend)).string();
                }

                if(isolate){fs::create_directories(saveDirectory);effective.retroRun->saveDirectory=saveDirectory.string();}
                const auto derived=output.attribute("config").value();if(*derived)effective.retroRun->config=derived;
                Game game;game.path=rom;auto request=GameLauncher().prepare(effective,game,base);
                if(slot>=0){const auto at=request.arguments.end()-2;
                    if(slot==0)request.arguments.insert(at,"--start-new");
                    else request.arguments.insert(at,{"--resume-slot",std::to_string(slot)});
                }
                auto launchReply=output.append_child("launch");
                launchReply.append_attribute("directory")=request.workingDirectory.c_str();
                launchReply.append_attribute("core")=request.corePath.c_str();
                launchReply.append_attribute("systemDirectory")=request.systemDirectory.c_str();
                for(const auto& argument:request.arguments)launchReply.append_child("arg").append_attribute("value")=argument.c_str();
                if(acknowledged=="false")if(const auto warning=checkFirmware(request,system)){
                    auto item=output.append_child("firmware");item.append_attribute("required")=warning->required;
                    item.append_attribute("directory")=warning->directory.c_str();item.append_attribute("expected")=warning->expected.c_str();
                }
            }
            reply.save(std::cout,"",pugi::format_raw);return 0;
        }
        auto inherited=output.append_child("option");
        inherited.append_attribute("source")="default";inherited.append_attribute("active")=!explicitChoice;
        inherited.append_attribute("label")=game?"Auto (system)":"Auto (global)";
        for(const auto& [name,label]:catalog)for(const auto* source:{"system","user"}){
            if(stateOnly.count(name))continue;
            const auto path=(std::string(source)=="system"?stable:user)/name;
            if(!fs::is_regular_file(path))continue;
            auto item=output.append_child("option");
            item.append_attribute("core")=name.c_str();item.append_attribute("label")=label.c_str();item.append_attribute("source")=source;
            item.append_attribute("active")=explicitChoice && name==explicitChoice.attribute("core").value() && std::string(source)==explicitChoice.attribute("source").value();
        }
        reply.save(std::cout,"",pugi::format_raw);return 0;
    }catch(const std::exception& error){output.append_attribute("error")=error.what();reply.save(std::cout,"",pugi::format_raw);return 1;}
}
