#include "ClockBackend.h"
#include <ctime>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <filesystem>
#include <stdexcept>
#include <fcntl.h>
#include <unistd.h>
#include <cerrno>
#include <memory>
#ifdef RETRORUN_CONNMAN_BACKEND
#include <dbus/dbus.h>
#endif
namespace clock_backend {
namespace {
constexpr const char* marker="/storage/.config/retrorun/manual-clock";
bool platform(){std::ifstream input("/etc/os-release");std::string line;while(std::getline(input,line))if(line=="ID=retrorunos" || line=="ID=\"retrorunos\"")return true;return false;}
std::time_t parse(const std::string& value){
    if(value.size()!=16 || value[4]!='-' || value[7]!='-' || value[10]!=' ' || value[13]!=':')throw std::runtime_error("Use YYYY-MM-DD HH:MM");
    std::tm local{};local.tm_isdst=-1;std::istringstream input(value);input>>std::get_time(&local,"%Y-%m-%d %H:%M");
    if(input.fail() || local.tm_year<120 || local.tm_year>199)throw std::runtime_error("Date must be between 2020 and 2099");
    const auto epoch=std::mktime(&local);std::tm check{};char rendered[32]{};
    if(epoch<0 || !localtime_r(&epoch,&check) || !std::strftime(rendered,sizeof(rendered),"%Y-%m-%d %H:%M",&check) || value!=rendered)throw std::runtime_error("Invalid local date or time");
    return epoch;
}
void timeUnit(bool start,const char* unit="systemd-timesyncd.service"){
#ifdef RETRORUN_CONNMAN_BACKEND
    DBusError error;dbus_error_init(&error);auto* bus=dbus_bus_get_private(DBUS_BUS_SYSTEM,&error);
    if(!bus || dbus_error_is_set(&error)){dbus_error_free(&error);if(bus){dbus_connection_close(bus);dbus_connection_unref(bus);}throw std::runtime_error("Time service unavailable");}
    dbus_connection_set_exit_on_disconnect(bus,false);
    auto* request=dbus_message_new_method_call("org.freedesktop.systemd1","/org/freedesktop/systemd1","org.freedesktop.systemd1.Manager",start?"StartUnit":"StopUnit");
    const char* mode="replace";
    if(!request){dbus_connection_close(bus);dbus_connection_unref(bus);throw std::runtime_error("Cannot allocate time request");}
    dbus_message_append_args(request,DBUS_TYPE_STRING,&unit,DBUS_TYPE_STRING,&mode,DBUS_TYPE_INVALID);
    auto* reply=dbus_connection_send_with_reply_and_block(bus,request,8000,&error);dbus_message_unref(request);
    const bool failed=!reply || dbus_error_is_set(&error);if(reply)dbus_message_unref(reply);dbus_error_free(&error);dbus_connection_close(bus);dbus_connection_unref(bus);
    if(failed)throw std::runtime_error("Cannot change automatic network time");
#else
    (void)start;(void)unit;throw std::runtime_error("Time service unavailable on this platform");
#endif
}
// ConnMan is the active NTP owner on RG351MP; stopping timesyncd alone does
// not stop its corrections. Use ConnMan's Clock API and persisted policy.
bool networkClock(const char* policy=nullptr){
#ifdef RETRORUN_CONNMAN_BACKEND
    DBusError error;dbus_error_init(&error);auto* raw=dbus_bus_get_private(DBUS_BUS_SYSTEM,&error);
    if(!raw || dbus_error_is_set(&error)){dbus_error_free(&error);if(raw){dbus_connection_close(raw);dbus_connection_unref(raw);}throw std::runtime_error("Network clock service unavailable");}
    const auto release=[](DBusConnection* bus){dbus_connection_close(bus);dbus_connection_unref(bus);};
    std::unique_ptr<DBusConnection,decltype(release)> bus(raw,release);dbus_connection_set_exit_on_disconnect(raw,false);
    using Message=std::unique_ptr<DBusMessage,decltype(&dbus_message_unref)>;
    Message request(dbus_message_new_method_call("net.connman","/","net.connman.Clock",policy?"SetProperty":"GetProperties"),dbus_message_unref);
    if(!request)throw std::runtime_error("Cannot allocate clock policy request");
    if(policy){
        const char* name="TimeUpdates";DBusMessageIter args,variant;dbus_message_iter_init_append(request.get(),&args);
        dbus_message_iter_append_basic(&args,DBUS_TYPE_STRING,&name);
        dbus_message_iter_open_container(&args,DBUS_TYPE_VARIANT,"s",&variant);
        dbus_message_iter_append_basic(&variant,DBUS_TYPE_STRING,&policy);dbus_message_iter_close_container(&args,&variant);
    }
    Message reply(dbus_connection_send_with_reply_and_block(raw,request.get(),8000,&error),dbus_message_unref);
    const bool failed=!reply || dbus_error_is_set(&error);dbus_error_free(&error);
    if(failed)throw std::runtime_error("Cannot access network clock policy");
    if(policy)return std::string(policy)=="auto";
    DBusMessageIter args,array;dbus_message_iter_init(reply.get(),&args);
    if(dbus_message_iter_get_arg_type(&args)!=DBUS_TYPE_ARRAY)throw std::runtime_error("Invalid clock policy response");
    dbus_message_iter_recurse(&args,&array);
    while(dbus_message_iter_get_arg_type(&array)==DBUS_TYPE_DICT_ENTRY){
        DBusMessageIter entry;dbus_message_iter_recurse(&array,&entry);const char* key=nullptr;
        if(dbus_message_iter_get_arg_type(&entry)==DBUS_TYPE_STRING){
            dbus_message_iter_get_basic(&entry,&key);dbus_message_iter_next(&entry);
            if(key && std::string(key)=="TimeUpdates" && dbus_message_iter_get_arg_type(&entry)==DBUS_TYPE_VARIANT){
                DBusMessageIter value;dbus_message_iter_recurse(&entry,&value);
                if(dbus_message_iter_get_arg_type(&value)==DBUS_TYPE_STRING){const char* text=nullptr;dbus_message_iter_get_basic(&value,&text);return text && std::string(text)=="auto";}
            }
        }
        dbus_message_iter_next(&array);
    }
    throw std::runtime_error("Clock policy is unavailable");
#else
    (void)policy;throw std::runtime_error("Network clock unavailable on this platform");
#endif
}
void saveManual(std::time_t epoch){
    std::filesystem::create_directories(std::filesystem::path(marker).parent_path());
    std::string temporary=std::string(marker)+".XXXXXX";const int fd=mkstemp(temporary.data());
    if(fd<0)throw std::runtime_error("Cannot save clock setting");
    const auto value=std::to_string(epoch)+"\n";const auto n=write(fd,value.data(),value.size());const bool synced=fsync(fd)==0;close(fd);
    if(n!=static_cast<ssize_t>(value.size()) || !synced || rename(temporary.c_str(),marker)){unlink(temporary.c_str());throw std::runtime_error("Cannot save clock setting");}
}
}
void handle(pugi::xml_node result,const std::map<std::string,std::string>& args){
    tzset();const auto operation=args.at("--operation");
    if(operation=="clock-validate"){result.append_attribute("epoch")=static_cast<long long>(parse(args.at("--datetime")));return;}
    const bool supported=platform();result.append_attribute("supported")=supported;
    if(!supported){if(operation!="clock-status")throw std::runtime_error("Clock controls require RetroRun OS");return;}
    if(operation=="clock-auto"){
        if(args.at("--enabled")=="true"){
            // Start after removing the persisted stop condition. Restore it if
            // systemd rejects the request, so UI never reports a failed apply.
            std::ifstream old(marker);std::string saved((std::istreambuf_iterator<char>(old)),{});
            if(unlink(marker) && errno!=ENOENT)throw std::runtime_error("Cannot enable network time");
            try{networkClock("auto");}catch(...){if(!saved.empty()){std::ofstream restore(marker);restore<<saved;}throw;}
        }else if(args.at("--enabled")=="false"){
            networkClock("manual");
            try{timeUnit(false);saveManual(std::time(nullptr));timeUnit(true,"retrorun-manual-clock.service");}catch(...){unlink(marker);try{networkClock("auto");}catch(...){}throw;}
        }else throw std::runtime_error("Invalid automatic time setting");
    }else if(operation=="clock-set"){
        const auto epoch=parse(args.at("--datetime"));
        if(!std::filesystem::exists(marker))throw std::runtime_error("Disable automatic network time before setting the clock");
        // Reconcile installations created before the ConnMan policy fix.
        networkClock("manual");timeUnit(false);
        timespec target{epoch,0};if(clock_settime(CLOCK_REALTIME,&target))throw std::runtime_error("Cannot set device clock");saveManual(epoch);
    }else if(operation=="clock-restore"){
        if(std::filesystem::exists(marker))networkClock("manual");
        std::ifstream input(marker);long long value=0;input>>value;
        if(input && value>=1577836800LL && value<4102444800LL && std::time(nullptr)<value){timespec target{static_cast<std::time_t>(value),0};if(clock_settime(CLOCK_REALTIME,&target))throw std::runtime_error("Cannot restore device clock");}
    }else if(operation=="clock-save"){
        if(std::filesystem::exists(marker))saveManual(std::time(nullptr));
    }else if(operation!="clock-status")throw std::runtime_error("Unsupported clock operation");
    result.append_attribute("automatic")=operation=="clock-save"?!std::filesystem::exists(marker):networkClock();
    const auto now=std::time(nullptr);std::tm local{};char value[32]{};
    if(localtime_r(&now,&local))std::strftime(value,sizeof(value),"%Y-%m-%d %H:%M",&local);
    result.append_attribute("local")=value;
}
}
