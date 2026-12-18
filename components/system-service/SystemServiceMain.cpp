#include "media/MediaStore.h"
// On-demand platform backend. ConnMan owns scanning/authentication/persistence;
// ALSA owns the mixer. No SDL, shell commands, Wi-Fi implementation or daemon.
#include <fstream>
#include <string_view>
#include <pugixml.hpp>
#include "AchievementAccount.h"
#include "AudioVolumeState.h"
#include "ScriptBundles.h"
#include "Sd2Service.h"
#include "archive/InternetArchiveClient.h"
#include "FileOperations.h"
#include "ClockBackend.h"
#include "RuntimeControls.h"
#include "NetworkDiagnostics.h"
#include "ScreenshotActions.h"
#include "CoreUpdates.h"
#include "BackupRestore.h"
#include "CloudAccounts.h"
#include "BackupManager.h"
#include "testsuite/TestService.h"
#include "freegames/FreeGames.h"
#include "AchievementActivity.h"
#include "manuals/ManualProvider.h"
#include <map>
#include <set>
#include <vector>
#include <string>
#include <stdexcept>
#include <memory>
#include <iostream>
#include <algorithm>
#include <chrono>
#include <unistd.h>
#ifdef RETRORUN_CONNMAN_BACKEND
#include <dbus/dbus.h>
#include <alsa/asoundlib.h>
namespace {
using Message=std::unique_ptr<DBusMessage,decltype(&dbus_message_unref)>;
struct Bus {
    DBusConnection* connection=nullptr;
    Bus(){DBusError error;dbus_error_init(&error);connection=dbus_bus_get_private(DBUS_BUS_SYSTEM,&error);
        const bool failed=dbus_error_is_set(&error);dbus_error_free(&error);
        if(!connection || failed)throw std::runtime_error("System network service unavailable");
        dbus_connection_set_exit_on_disconnect(connection,false);
    }
    ~Bus(){if(connection){dbus_connection_close(connection);dbus_connection_unref(connection);}}
};
Message message(const char* path,const char* interface,const char* method){
    Message result(dbus_message_new_method_call("net.connman",path,interface,method),dbus_message_unref);
    if(!result)throw std::runtime_error("Cannot allocate network request");return result;
}
Message call(Bus& bus,Message request,int timeout=8000){
    DBusError error;dbus_error_init(&error);
    auto* raw=dbus_connection_send_with_reply_and_block(bus.connection,request.get(),timeout,&error);
    const bool failed=dbus_error_is_set(&error);dbus_error_free(&error);
    Message reply(raw,dbus_message_unref);
    if(failed || !reply)throw std::runtime_error("Network request failed");return reply;
}
std::map<std::string,std::string> properties(DBusMessageIter iterator){
    std::map<std::string,std::string> result;
    if(dbus_message_iter_get_arg_type(&iterator)!=DBUS_TYPE_ARRAY)return result;
    DBusMessageIter items;dbus_message_iter_recurse(&iterator,&items);
    while(dbus_message_iter_get_arg_type(&items)==DBUS_TYPE_DICT_ENTRY){
        DBusMessageIter entry;dbus_message_iter_recurse(&items,&entry);const char* key=nullptr;
        if(dbus_message_iter_get_arg_type(&entry)!=DBUS_TYPE_STRING)break;
        dbus_message_iter_get_basic(&entry,&key);dbus_message_iter_next(&entry);
        if(dbus_message_iter_get_arg_type(&entry)!=DBUS_TYPE_VARIANT)break;
        DBusMessageIter value;dbus_message_iter_recurse(&entry,&value);
        const auto type=dbus_message_iter_get_arg_type(&value);
        if(type==DBUS_TYPE_STRING){const char* text=nullptr;dbus_message_iter_get_basic(&value,&text);result[key]=text?text:"";}
        else if(type==DBUS_TYPE_BOOLEAN){dbus_bool_t enabled;dbus_message_iter_get_basic(&value,&enabled);result[key]=enabled?"true":"false";}
        else if(type==DBUS_TYPE_BYTE){unsigned char byte;dbus_message_iter_get_basic(&value,&byte);result[key]=std::to_string(byte);}
        else if(type==DBUS_TYPE_ARRAY){
            DBusMessageIter array;dbus_message_iter_recurse(&value,&array);std::string text;
            while(dbus_message_iter_get_arg_type(&array)==DBUS_TYPE_STRING){const char* item=nullptr;dbus_message_iter_get_basic(&array,&item);if(!text.empty())text+=' ';text+=item?item:"";dbus_message_iter_next(&array);}
            result[key]=text;
        }
        dbus_message_iter_next(&items);
    }
    return result;
}
struct Object{std::string path;std::map<std::string,std::string> values;};
std::vector<Object> objects(Bus& bus,const char* method){
    auto reply=call(bus,message("/","net.connman.Manager",method));DBusMessageIter root;
    if(!dbus_message_iter_init(reply.get(),&root) || dbus_message_iter_get_arg_type(&root)!=DBUS_TYPE_ARRAY)throw std::runtime_error("Invalid network service response");
    DBusMessageIter array;dbus_message_iter_recurse(&root,&array);std::vector<Object> result;
    while(dbus_message_iter_get_arg_type(&array)==DBUS_TYPE_STRUCT && result.size()<256){
        DBusMessageIter structure;dbus_message_iter_recurse(&array,&structure);const char* path=nullptr;
        if(dbus_message_iter_get_arg_type(&structure)!=DBUS_TYPE_OBJECT_PATH)break;
        dbus_message_iter_get_basic(&structure,&path);dbus_message_iter_next(&structure);
        result.push_back({path?path:"",properties(structure)});dbus_message_iter_next(&array);
    }
    return result;
}
struct Agent{std::string password;bool requested=false,reportedError=false;};
DBusHandlerResult agentCall(DBusConnection* connection,DBusMessage* request,void* data){
    auto* agent=static_cast<Agent*>(data);DBusMessage* response=nullptr;
    if(dbus_message_is_method_call(request,"net.connman.Agent","RequestInput")){
        agent->requested=true;
        if(agent->password.empty())response=dbus_message_new_error(request,"net.connman.Agent.Error.Canceled","Password required");
        else{
            response=dbus_message_new_method_return(request);DBusMessageIter root,array,entry,variant;
            dbus_message_iter_init_append(response,&root);dbus_message_iter_open_container(&root,DBUS_TYPE_ARRAY,"{sv}",&array);
            dbus_message_iter_open_container(&array,DBUS_TYPE_DICT_ENTRY,nullptr,&entry);const char* key="Passphrase";const char* value=agent->password.c_str();
            dbus_message_iter_append_basic(&entry,DBUS_TYPE_STRING,&key);dbus_message_iter_open_container(&entry,DBUS_TYPE_VARIANT,"s",&variant);
            dbus_message_iter_append_basic(&variant,DBUS_TYPE_STRING,&value);dbus_message_iter_close_container(&entry,&variant);
            dbus_message_iter_close_container(&array,&entry);dbus_message_iter_close_container(&root,&array);
        }
    }else if(dbus_message_is_method_call(request,"net.connman.Agent","ReportError")){agent->reportedError=true;response=dbus_message_new_method_return(request);}
    else if(dbus_message_is_method_call(request,"net.connman.Agent","Release") || dbus_message_is_method_call(request,"net.connman.Agent","Cancel"))response=dbus_message_new_method_return(request);
    else if(dbus_message_is_method_call(request,"net.connman.Agent","RequestBrowser"))response=dbus_message_new_error(request,"net.connman.Agent.Error.Canceled","Browser authentication unavailable");
    else return DBUS_HANDLER_RESULT_NOT_YET_HANDLED;
    if(response){dbus_connection_send(connection,response,nullptr);dbus_message_unref(response);}
    return DBUS_HANDLER_RESULT_HANDLED;
}
void connect(Bus& bus,const std::string& path,const std::string& password){
    Agent agent{password};DBusObjectPathVTable table{};table.message_function=agentCall;
    const char* agentPath="/org/retrorun/NetworkAgent";
    if(!dbus_connection_register_object_path(bus.connection,agentPath,&table,&agent))throw std::runtime_error("Cannot register network agent");
    auto registration=message("/","net.connman.Manager","RegisterAgent");dbus_message_append_args(registration.get(),DBUS_TYPE_OBJECT_PATH,&agentPath,DBUS_TYPE_INVALID);call(bus,std::move(registration));
    auto request=message(path.c_str(),"net.connman.Service","Connect");DBusPendingCall* pending=nullptr;
    if(!dbus_connection_send_with_reply(bus.connection,request.get(),&pending,25000) || !pending)throw std::runtime_error("Cannot connect network");
    const auto deadline=std::chrono::steady_clock::now()+std::chrono::seconds(26);
    while(!agent.reportedError && !dbus_pending_call_get_completed(pending) && std::chrono::steady_clock::now()<deadline){
        if(!dbus_connection_read_write_dispatch(bus.connection,100))break;
    }
    Message reply(dbus_pending_call_get_completed(pending)?dbus_pending_call_steal_reply(pending):nullptr,dbus_message_unref);dbus_pending_call_cancel(pending);dbus_pending_call_unref(pending);
    dbus_connection_unregister_object_path(bus.connection,agentPath);
    if(!reply || dbus_message_get_type(reply.get())==DBUS_MESSAGE_TYPE_ERROR || agent.reportedError)
        throw std::runtime_error(agent.requested && password.empty()?"Password required":"Connection failed; check password and signal");
}
void network(pugi::xml_node root,const std::map<std::string,std::string>& args,const std::string& password){
    Bus bus;auto technologies=objects(bus,"GetTechnologies");auto services=objects(bus,"GetServices");
    auto wifi=std::find_if(technologies.begin(),technologies.end(),[](Object& object){return object.values["Type"]=="wifi";});
    if(wifi==technologies.end())throw std::runtime_error("No supported Wi-Fi adapter detected");
    const auto operation=args.at("--operation");
    if(operation=="wifi-power"){
        if(!args.count("--enabled") || (args.at("--enabled")!="true" && args.at("--enabled")!="false"))throw std::runtime_error("Invalid Wi-Fi state");
        auto request=message(wifi->path.c_str(),"net.connman.Technology","SetProperty");DBusMessageIter root,variant;dbus_message_iter_init_append(request.get(),&root);
        const char* key="Powered";dbus_bool_t enabled=args.at("--enabled")=="true";
        dbus_message_iter_append_basic(&root,DBUS_TYPE_STRING,&key);dbus_message_iter_open_container(&root,DBUS_TYPE_VARIANT,"b",&variant);
        dbus_message_iter_append_basic(&variant,DBUS_TYPE_BOOLEAN,&enabled);dbus_message_iter_close_container(&root,&variant);call(bus,std::move(request));
    }else if(operation=="wifi-scan")call(bus,message(wifi->path.c_str(),"net.connman.Technology","Scan"),15000);
    else if(operation=="wifi-connect" || operation=="wifi-disconnect"){
        if(!args.count("--service"))throw std::runtime_error("No network selected");
        auto selected=std::find_if(services.begin(),services.end(),[&](Object& object){return object.path==args.at("--service") && object.values["Type"]=="wifi";});
        if(selected==services.end())throw std::runtime_error("Network no longer available; scan again");
        if(operation=="wifi-connect")connect(bus,selected->path,password);
        else call(bus,message(selected->path.c_str(),"net.connman.Service","Disconnect"));
    }else if(operation!="wifi-status")throw std::runtime_error("Unsupported network operation");
    if(operation!="wifi-status"){
        technologies=objects(bus,"GetTechnologies");services=objects(bus,"GetServices");
        wifi=std::find_if(technologies.begin(),technologies.end(),[](Object& object){return object.values["Type"]=="wifi";});
    }
    root.append_attribute("wifi")=true;root.append_attribute("powered")=wifi!=technologies.end() && wifi->values["Powered"]=="true";
    for(auto& service:services){
        if(service.values["Type"]!="wifi" || service.values["Name"].empty())continue;
        auto node=root.append_child("network");node.append_attribute("id")=service.path.c_str();node.append_attribute("name")=service.values["Name"].c_str();
        node.append_attribute("state")=service.values["State"].c_str();node.append_attribute("strength")=service.values["Strength"].c_str();
        node.append_attribute("security")=service.values["Security"].c_str();node.append_attribute("remembered")=service.values["Favorite"]=="true";
    }
}
void volume(pugi::xml_node root,const std::map<std::string,std::string>& args){
    snd_mixer_t* mixer=nullptr;
    if(snd_mixer_open(&mixer,0)<0)throw std::runtime_error("Audio mixer unavailable");
    struct Cleanup{snd_mixer_t* value;~Cleanup(){snd_mixer_close(value);}} cleanup{mixer};
    if(snd_mixer_attach(mixer,"default")<0 || snd_mixer_selem_register(mixer,nullptr,nullptr)<0 || snd_mixer_load(mixer)<0)throw std::runtime_error("Audio mixer unavailable");
    snd_mixer_elem_t* selected=nullptr;
    std::ifstream modelFile("/proc/device-tree/model",std::ios::binary);
    std::string model;
    std::getline(modelFile,model,'\0');
    const bool rk817=model=="Anbernic RG353M" || model=="Anbernic RG353P" || model=="Anbernic RG353V" ||
                     model=="Anbernic RG503";
    for(const char* name:{(rk817 || model=="Anbernic RG552")?"DAC":"Playback","Master","Headphone","Speaker","PCM"}){
        for(auto* element=snd_mixer_first_elem(mixer);element;element=snd_mixer_elem_next(element))
            if(snd_mixer_selem_is_active(element) && snd_mixer_selem_has_playback_volume(element) && std::string(snd_mixer_selem_get_name(element))==name){selected=element;break;}
        if(selected)break;
    }
    if(!selected)throw std::runtime_error("Audio volume control unavailable");
    long minimum=0,maximum=0,current=0;snd_mixer_selem_get_playback_volume_range(selected,&minimum,&maximum);
    // The RG353 RK817 codec advertises 255 but accepts only 0–252.
    if(rk817 && maximum==255 && std::string_view(snd_mixer_selem_get_name(selected))=="DAC")maximum=252;
    if(maximum<=minimum || maximum-minimum>1000000000)throw std::runtime_error("Audio volume control unavailable");
    if(snd_mixer_selem_get_playback_volume(selected,SND_MIXER_SCHN_FRONT_LEFT,&current)<0)throw std::runtime_error("Cannot read audio volume");
    const auto operation=args.at("--operation");
    if(operation!="volume-status"){
        const auto config=args.find("--config");
        if(operation=="volume-enable" && (config==args.end() || config->second.empty()))throw std::runtime_error("Audio state path unavailable");
        long gain=current;
        if(operation=="volume-set"){
            const auto found=args.find("--percent");if(found==args.end() || found->second.empty() || found->second.find_first_not_of("0123456789")!=std::string::npos || found->second.size()>3)throw std::runtime_error("Invalid volume");
            const int value=std::stoi(found->second);if(value>100)throw std::runtime_error("Invalid volume");
            gain=minimum+((maximum-minimum)*value+99)/100;
        }else{
            const auto enabled=args.find("--enabled");
            if(enabled==args.end() || (enabled->second!="true" && enabled->second!="false"))throw std::runtime_error("Invalid audio state");
            gain=enabled->second=="true"?(current>minimum?current:minimum+audio_volume::remembered(config->second,static_cast<int>(maximum-minimum))):minimum;
        }
        // A zero gain mutes without switching the codec route.
        if(snd_mixer_selem_set_playback_volume_all(selected,gain)<0)throw std::runtime_error("Cannot set audio volume");
        if(config!=args.end() && !config->second.empty()){
            const std::filesystem::path audible=config->second;
            const auto master=audible.parent_path()/"audio-master.state";
            const auto range=maximum-minimum;
            const int percent=static_cast<int>(((gain-minimum)*100+range/2)/range);
            audio_volume::remember(audible,static_cast<int>((gain>minimum?gain:current)-minimum),static_cast<int>(range));
            audio_volume::remember(master,percent,100,0);
        }
    }
    snd_mixer_handle_events(mixer);
    if(snd_mixer_selem_get_playback_volume(selected,SND_MIXER_SCHN_FRONT_LEFT,&current)<0)throw std::runtime_error("Cannot read audio volume");
    const int percent=std::clamp(int(((current-minimum)*100+(maximum-minimum)/2)/(maximum-minimum)),0,100);
    root.append_attribute("volume")=percent;root.append_attribute("enabled")=current>minimum;

}
}
#endif
int main(int argc,char** argv){
    alarm(30);pugi::xml_document reply;auto root=reply.append_child("systemResult");
    try{
        std::map<std::string,std::string> args;
        const std::set<std::string> allowed{"--token","--partition","--cache-root","--per-card","--legacy-catalog","--read-only","--operation","--enabled","--service","--percent","--config","--cache","--offset","--game","--badge","--refresh","--root","--path","--target-root","--destination","--overwrite","--recursive","--datetime","--key","--value","--systems","--system","--core","--manifest","--preferences","--query","--page","--identifier","--filename","--scope"};
        for(int i=1;i<argc;i+=2){if(i+1>=argc || !allowed.count(argv[i]) || !args.emplace(argv[i],argv[i+1]).second || args[argv[i]].size()>1024)throw std::runtime_error("Invalid system request");}
        const auto operation=args.at("--operation");
        if(operation=="screenshots-delete" || operation=="screenshots-delete-all"){
            alarm(120);screenshot_actions::remove(root,std::cin,args["--path"],operation=="screenshots-delete-all");reply.save(std::cout,"",pugi::format_raw);return 0;
        }
        if(operation.rfind("media-",0)==0){alarm(360);media::handle(root,args);reply.save(std::cout,"",pugi::format_raw);return 0;}
        if(operation.rfind("sd2-",0)==0){alarm(operation=="sd2-format"?600:90);sd2_service::handle(root,args);reply.save(std::cout,"",pugi::format_raw);return 0;}
        if(operation.rfind("scripts-",0)==0){alarm(operation=="scripts-run"?320:30);script_bundles::handle(root,args);reply.save(std::cout,"",pugi::format_raw);return 0;}
        if(operation.rfind("archive-",0)==0){alarm((operation=="archive-download" || operation=="archive-preview")?3660:60);internet_archive::handle(root,args);reply.save(std::cout,"",pugi::format_raw);return 0;}
        if(operation.rfind("manual-",0)==0){alarm(180);manuals::handle(root,args);reply.save(std::cout,"",pugi::format_raw);return 0;}
        if(operation.rfind("cloud-",0)==0){alarm(900);cloud::handle(root,args,std::cin);reply.save(std::cout,"",pugi::format_raw);return 0;}
        if(operation.rfind("demoscene-catalog-",0)==0){alarm(1800);free_games::handleDemoScene(root,args);reply.save(std::cout,"",pugi::format_raw);return 0;}
        if(operation.rfind("freegames-",0)==0){alarm(1800);free_games::handle(root,args);reply.save(std::cout,"",pugi::format_raw);return 0;}
        if(operation.rfind("tests-",0)==0){alarm(1800);emulator_tests::handle(root,args);reply.save(std::cout,"",pugi::format_raw);return 0;}
        if(operation.rfind("backup-",0)==0){alarm(3600);if(backup_manager::handles(operation))backup_manager::handle(root,args,std::cin);else backup_restore::handle(root,args);reply.save(std::cout,"",pugi::format_raw);return 0;}
        if(operation.rfind("cores-",0)==0){alarm(360);core_updates::handle(root,args);reply.save(std::cout,"",pugi::format_raw);return 0;}
        if(operation.rfind("controls-",0)==0){runtime_controls::handle(root,args);reply.save(std::cout,"",pugi::format_raw);return 0;}
        if(operation.rfind("clock-",0)==0){clock_backend::handle(root,args);reply.save(std::cout,"",pugi::format_raw);return 0;}
        if(operation.rfind("files-",0)==0){alarm(3600);file_operations::handle(root,args);reply.save(std::cout,"",pugi::format_raw);return 0;}
        if(operation=="achievements-games" || operation=="achievements-trophies" || operation=="achievements-badge"){
            achievement_activity::handle(root,args);reply.save(std::cout,"",pugi::format_raw);return 0;
        }
        if(operation.rfind("achievements-",0)==0){
            achievement_account::handle(root,args,std::cin);reply.save(std::cout,"",pugi::format_raw);return 0;
        }
        if(operation=="network-diagnostics"){
#ifdef RETRORUN_CONNMAN_BACKEND
            try{auto statusArgs=args;statusArgs["--operation"]="wifi-status";network(root,statusArgs,{});}
            catch(const std::exception&){root.append_attribute("wifiUnavailable")=true;}
#else
            root.append_attribute("wifiUnavailable")=true;
#endif
            network_diagnostics::inspect(root);reply.save(std::cout,"",pugi::format_raw);return 0;
        }
#ifdef RETRORUN_CONNMAN_BACKEND
        if(operation.rfind("wifi-",0)==0){
            std::string secret;
            if(operation=="wifi-connect"){
                char c;while(std::cin.get(c) && c!='\n'){if(secret.size()>=128)throw std::runtime_error("Password too long");if(static_cast<unsigned char>(c)<32)throw std::runtime_error("Invalid password");secret+=c;}
            }
            network(root,args,secret);std::fill(secret.begin(),secret.end(),'\0');
        }else if(operation=="volume-status" || operation=="volume-set" || operation=="volume-enable")volume(root,args);
        else throw std::runtime_error("Unsupported system operation");
#else
        (void)operation;throw std::runtime_error("This platform backend is unavailable");
#endif
        reply.save(std::cout,"",pugi::format_raw);return 0;
    }catch(const achievement_account::AuthenticationRequired& error){reply.reset();root=reply.append_child("systemResult");root.append_attribute("authRequired")=true;root.append_attribute("error")=error.what();reply.save(std::cout,"",pugi::format_raw);return 1;}
    catch(const cloud::Error& error){reply.reset();root=reply.append_child("systemResult");root.append_attribute("error")=error.what();root.append_attribute("code")=error.code.c_str();reply.save(std::cout,"",pugi::format_raw);return 1;}
    catch(const std::exception& error){reply.reset();root=reply.append_child("systemResult");root.append_attribute("error")=error.what();reply.save(std::cout,"",pugi::format_raw);return 1;}
}
