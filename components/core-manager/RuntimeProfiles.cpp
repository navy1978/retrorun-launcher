#include "RuntimeProfiles.h"
#include "InputMappings.h"
#include "RuntimeSettingDescriptions.h"
#include "config/config_file.h"
#include <fstream>
#include <sstream>
#include <vector>
#include <algorithm>
#include <stdexcept>
#include <cstdlib>
#include <cerrno>
#include <fcntl.h>
#include <unistd.h>

namespace fs=std::filesystem;
namespace {
struct Definition{const char* key;const char* label;std::vector<std::string> values;std::string runtimeDefault;bool menuVisible=true;bool text=false;};
const std::vector<Definition> definitions=[] {std::vector<Definition> result{
    // The pinned runtime initializes opt_aspect to 0.0f, i.e. core-provided/auto.
    {"retrorun_aspect_ratio","Aspect ratio",{"auto","4:3","3:2","1:1","16:9","16:10","5:4","2:1"},"auto"},
    {"retrorun_pixel_perfect","Pixel perfect",{"false","true"}},
    {"retrorun_auto_save","Auto save state",{"false","true"}},
    {"retrorun_auto_load","Auto load state",{"false","true"}},
    {"retrorun_fps_counter","FPS counter",{"false","true"}},
    {"retrorun_analog_to_digital","Analog to digital",{"none","left","right","left_forced","right_forced"}},
    {"retrorun_audio_buffer","Audio buffer",{"-1","256","512","1024","2048","4096"}},
    {"retrorun_audio_stable_buffer","Stable audio buffer",{"false","true"}},
    {"retrorun_swap_l1r1_with_l2r2","Swap triggers",{"false","true"}},
    {"retrorun_swap_sticks","Swap analog sticks",{"false","true"}},
    {"retrorun_tate_mode","Tate mode",{"auto","disabled","enabled","reverted"}},
    {"retrorun_loop_declared_fps","Use declared frame rate",{"false","true"}},
    {"retrorun_mouse_speed_factor","Mouse speed",{"1","2","3","4","5","6","7","8","9","10"}},
    {"retrorun_flycast_game_profile","Flycast performance catalog",{"disabled","best_validated","best_performance"},"disabled"},
    {"retrorun_runtime_backend","Runtime backend",{"go2","sdl2"}}
};
    // Additional in-game menu settings are validated/persisted by the bridge,
    // without adding backend-specific controls to the launcher's common menu.
    for(const auto* key:{"retrorun_show_loading_screen","retrorun_alternative_input_mode","retrorun_disable_rumble","retrorun_force_audio_multithread","retrorun_force_video_multithread","retrorun_adaptive_frameskip","retrorun_achievements_unofficial","retrorun_achievements_encore","retrorun_log_to_file","retrorun_enable_key_log","retrorun_vsync","retrorun_drm_direct_scanout"})result.push_back({key,key,{"false","true"},{},false});
    for(auto item:std::vector<Definition>{
        {"retrorun_video_filter","Video filter",{"off","nearest","linear"},{},false},
        {"retrorun_video_shader","Shader",{"off","scanlines","crt"},{},false},
        {"retrorun_ui_profile","UI profile",{"auto","handheld","desktop"},{},false},
        {"retrorun_video_renderer","Renderer",{"auto","software","opengl","vulkan"},{},false},
        {"retrorun_frameskip","Frameskip",{"0","1","2","3","4","5"},{},false},
        {"retrorun_video_multithread_mode","Threaded video",{"auto","enabled","disabled"},{},false},
        {"retrorun_log_level","Log level",{"DEBUG","INFO","WARNING","ERROR"},{},false},
        {"retrorun_core_log_level","Core log level",{"DEBUG","INFO","WARNING","ERROR"},{},false}
    })result.push_back(std::move(item));
    result.push_back({"retrorun_decorations","Decorations",{"auto","off"},{},false});
    result.push_back({"retrorun_decoration_source","Decoration source",{},{},false,true});
    result.push_back({"retrorun_decoration_pack","Decoration pack",{},{},false,true});
    result.push_back({"retrorun_achievements_enabled","RetroAchievements",{"true","false"},{},false});
    std::vector<std::string> buttons;for(const auto* button:runtime_input::buttons)buttons.emplace_back(button);
    for(const auto& mapping:runtime_input::mappings)result.push_back({mapping.key,mapping.label,buttons});
    return result;
}();
std::string valueLabel(const std::string& value){
    static const std::map<std::string,std::string> labels{{"go2","Classic (GO2)"},{"sdl2","SDL2"},{"true","ON"},{"false","OFF"},{"auto","Auto"},{"-1","Frame rate based"},{"none","Off"},{"left","Left analog"},{"right","Right analog"},{"left_forced","Left analog (forced)"},{"right_forced","Right analog (forced)"},{"enabled","Enabled"},{"disabled","Disabled"},{"reverted","Reversed"}};
    const auto found=labels.find(value);return found==labels.end()?value:found->second;
}
std::string read(const fs::path& path){
    if(!fs::is_regular_file(path) || fs::file_size(path)>1024*1024)throw std::runtime_error("Invalid base RetroRun configuration");
    std::ifstream file(path,std::ios::binary);if(!file)throw std::runtime_error("Cannot read RetroRun configuration");
    return {std::istreambuf_iterator<char>(file),{}};
}
bool valid(const Definition& definition,const std::string& value){
    if(std::string(definition.key)=="retrorun_tate_mode" && value=="reversed")return true;
    return definition.text?value.size()<=512 && std::none_of(value.begin(),value.end(),[](unsigned char c){return c<32 || c==127;}):std::find(definition.values.begin(),definition.values.end(),value)!=definition.values.end();
}
void merge(pugi::xml_node scope,std::map<std::string,std::string>& values,const CoreOptions& options,std::string& warning){
    for(auto item:scope.children("setting")){
        const std::string key=item.attribute("key").value(),value=item.attribute("value").value();
        const std::string core=item.attribute("core").value();
        if(!core.empty()){
            if(core!=options.core)continue;
            const auto definition=std::find_if(options.definitions.begin(),options.definitions.end(),[&](const CoreOption& d){return key==d.key;});
            if(definition==options.definitions.end() || std::none_of(definition->values.begin(),definition->values.end(),[&](const CoreOptionValue& v){return v.value==value;})){
                warning="Saved core options no longer match this core build; reset overrides or refresh its option catalog";continue;
            }
            values[key]=value;continue;
        }
        const auto definition=std::find_if(definitions.begin(),definitions.end(),[&](const Definition& d){return key==d.key;});
        if(definition==definitions.end() || !valid(*definition,value))
            throw std::runtime_error("Invalid saved RetroRun setting");
        values[key]=key=="retrorun_tate_mode" && value=="reversed"?"reverted":value;
    }
}
}
void setRuntimeSetting(pugi::xml_node scope,const std::string& key,const std::string& value,const CoreOptions& options){
    const auto definition=std::find_if(definitions.begin(),definitions.end(),[&](const Definition& d){return key==d.key;});
    const auto coreOption=std::find_if(options.definitions.begin(),options.definitions.end(),[&](const CoreOption& d){return key==d.key;});
    const bool core=definition==definitions.end() && coreOption!=options.definitions.end();
    if(definition==definitions.end() && !core)throw std::runtime_error("Unsupported RetroRun setting");
    if(value!="inherit" && (core?std::none_of(coreOption->values.begin(),coreOption->values.end(),[&](const CoreOptionValue& v){return v.value==value;}):!valid(*definition,value)))throw std::runtime_error("Unsupported RetroRun setting value");
    for(auto item=scope.child("setting");item;){auto next=item.next_sibling("setting");if(key==item.attribute("key").value() && (core?options.core==item.attribute("core").value():!*item.attribute("core").value()))scope.remove_child(item);item=next;}
    if(value!="inherit"){auto item=scope.append_child("setting");item.append_attribute("key")=key.c_str();item.append_attribute("value")=value.c_str();if(core)item.append_attribute("core")=options.core.c_str();}
}
RuntimeProfile runtimeProfile(pugi::xml_node output,pugi::xml_node launch,pugi::xml_node system,pugi::xml_node game,pugi::xml_node scope,const fs::path& base,bool gameScope,const CoreOptions& options,pugi::xml_node global,pugi::xml_node core){
    RuntimeProfile result;
    const std::string file=launch.child_value("config");
    if(!file.empty()){
        fs::path path=file;
        if(file.rfind("~/",0)==0){const char* home=std::getenv("HOME");if(!home)throw std::runtime_error("HOME unavailable");path=fs::path(home)/file.substr(2);}
        result.basePath=fs::absolute(path.is_relative()?base/path:path).lexically_normal();
        result.baseText=read(result.basePath);std::istringstream input(result.baseText);
        result.baseValues=rr::config::parse(input).values;
    }
    std::map<std::string,std::string> defaults,globalValues,coreValues,systemValues,gameValues,scopeValues;
    merge(launch.child("defaults"),defaults,options,result.warning);
    merge(global,globalValues,options,result.warning);merge(core,coreValues,options,result.warning);
    merge(system,systemValues,options,result.warning);merge(game,gameValues,options,result.warning);merge(scope,scopeValues,options,result.warning);
    result.manualCore=options.core.find("flycast")!=std::string::npos && (bool(system.attribute("core")) || bool(game.attribute("core")));
    result.overrides=defaults;for(const auto& [key,value]:globalValues)result.overrides[key]=value;for(const auto& [key,value]:coreValues)result.overrides[key]=value;for(const auto& [key,value]:systemValues)result.overrides[key]=value;for(const auto& [key,value]:gameValues)result.overrides[key]=value;
    if(!output)return result;
    const auto inheritedValue=[&](const std::string& key,const std::string& fallback){
        std::string value=fallback;
        for(const auto* values:{&result.baseValues,&defaults,&globalValues,&coreValues}){
            const auto found=values->find(key);if(found!=values->end())value=found->second;
        }
        if(gameScope){const auto found=systemValues.find(key);if(found!=systemValues.end())value=found->second;}
        return value;
    };
    for(const auto& definition:definitions){
        if(!definition.menuVisible)continue;
        const std::string key=definition.key;
        if(key.rfind("retrorun_flycast_",0)==0 && options.core.find("flycast")==std::string::npos)continue;
        auto setting=output.append_child("setting");setting.append_attribute("key")=definition.key;setting.append_attribute("label")=definition.label;
        setting.append_attribute("group")="runtime";
        setting.append_attribute("description")=runtimeSettingDescription(key);
        const auto overridden=scopeValues.find(key);
        setting.append_attribute("overridden")=overridden!=scopeValues.end();
        const auto current=result.overrides.find(key),baseValue=result.baseValues.find(key);
        std::string value=current!=result.overrides.end()?current->second:baseValue!=result.baseValues.end()?baseValue->second:definition.runtimeDefault;
        if(definition.values.size()==2 && definition.values.front()=="false"){
            bool enabled=false;if(rr::config::parseBoolean(value,enabled))value=enabled?"true":"false";
        }
        setting.append_attribute("value")=value.c_str();
        const auto display=value=="auto" && key=="retrorun_aspect_ratio"?"Auto (core)":value=="auto" && key=="retrorun_tate_mode"?"Auto (orientation)":valueLabel(value);
        setting.append_attribute("display")=value.empty()?"Auto":display.c_str();
        setting.append_attribute("positive")=!value.empty() && value!="false" && value!="none" && value!="disabled";
        setting.append_attribute("origin")=gameValues.count(key)?"game":systemValues.count(key)?"system":coreValues.count(key)?"core":globalValues.count(key)?"global":baseValue!=result.baseValues.end()?"configured":"runtime";
        auto inherited=setting.append_child("choice");inherited.append_attribute("value")="inherit";inherited.append_attribute("active")=overridden==scopeValues.end();
        inherited.append_attribute("label")=gameScope?"Auto (system)":"Auto (global)";
        auto inheritedRaw=inheritedValue(key,definition.runtimeDefault);
        if(definition.values.size()==2 && definition.values.front()=="false"){
            bool enabled=false;if(rr::config::parseBoolean(inheritedRaw,enabled))inheritedRaw=enabled?"true":"false";
        }
        inherited.append_attribute("display")=(inheritedRaw=="auto" && key=="retrorun_aspect_ratio"?"Auto (core)":inheritedRaw=="auto" && key=="retrorun_tate_mode"?"Auto (orientation)":valueLabel(inheritedRaw)).c_str();
        for(const auto& item:definition.values){
            auto choice=setting.append_child("choice");choice.append_attribute("value")=item.c_str();
            const auto label=item=="auto" && key=="retrorun_aspect_ratio"?"Auto (core)":item=="auto" && key=="retrorun_tate_mode"?"Auto (orientation)":valueLabel(item);
            choice.append_attribute("label")=label.c_str();choice.append_attribute("active")=overridden!=scopeValues.end() && overridden->second==item;
        }
    }
    for(const auto& definition:options.definitions){
        auto setting=output.append_child("setting");setting.append_attribute("key")=definition.key.c_str();setting.append_attribute("label")=definition.label.c_str();setting.append_attribute("group")="core";
        if(!definition.category.empty())setting.append_attribute("category")=definition.category.c_str();
        if(!definition.description.empty())setting.append_attribute("description")=definition.description.c_str();
        const auto current=result.overrides.find(definition.key),baseValue=result.baseValues.find(definition.key),overridden=scopeValues.find(definition.key);
        const auto value=current!=result.overrides.end()?current->second:baseValue!=result.baseValues.end()?baseValue->second:definition.defaultValue;
        const auto selected=std::find_if(definition.values.begin(),definition.values.end(),[&](const CoreOptionValue& v){return v.value==value;});
        setting.append_attribute("value")=value.c_str();setting.append_attribute("display")=(selected!=definition.values.end()?selected->label:value).c_str();setting.append_attribute("overridden")=overridden!=scopeValues.end();
        setting.append_attribute("origin")=gameValues.count(definition.key)?"game":systemValues.count(definition.key)?"system":coreValues.count(definition.key)?"core":globalValues.count(definition.key)?"global":baseValue!=result.baseValues.end()?"configured":"core";
        setting.append_attribute("positive")=value!="false" && value!="disabled" && value!="off";
        auto inherited=setting.append_child("choice");inherited.append_attribute("value")="inherit";inherited.append_attribute("label")=gameScope?"Auto (system)":"Auto (global)";inherited.append_attribute("active")=overridden==scopeValues.end();
        const auto inheritedRaw=inheritedValue(definition.key,definition.defaultValue);
        const auto inheritedChoice=std::find_if(definition.values.begin(),definition.values.end(),[&](const CoreOptionValue& v){return v.value==inheritedRaw;});
        inherited.append_attribute("display")=(inheritedChoice!=definition.values.end()?inheritedChoice->label:inheritedRaw).c_str();
        for(const auto& entry:definition.values){auto choice=setting.append_child("choice");choice.append_attribute("value")=entry.value.c_str();choice.append_attribute("label")=entry.label.c_str();choice.append_attribute("active")=overridden!=scopeValues.end() && overridden->second==entry.value;}
    }
    return result;
}
fs::path materializeProfile(const RuntimeProfile& profile,const fs::path& preferences){
    if(!profile.warning.empty())throw std::runtime_error(profile.warning);
    if(profile.managedSettings.empty() && profile.overrides.empty() && (!profile.manualCore || profile.basePath.empty()))return profile.basePath;
    if(profile.basePath.empty())throw std::runtime_error("Base RetroRun configuration is required for overrides");
    std::string text=profile.baseText+"\n# RetroRun OS system/game overrides\n";
    for(const auto& [key,value]:profile.overrides)text+=key+" = "+rr::config::encodeValue(value)+"\n";
    std::string protectedKeys;
    for(const auto& item:profile.overrides){if(!protectedKeys.empty())protectedKeys+=',';protectedKeys+=item.first;}
    if(profile.manualCore){if(!protectedKeys.empty())protectedKeys+=',';protectedKeys+="retrorun_flycast_core_variant";}
    text+="retrorun_flycast_manual_overrides = "+rr::config::encodeValue(protectedKeys)+"\n";
    for(const auto& [key,value]:profile.managedSettings)text+=key+" = "+rr::config::encodeValue(value)+"\n";
    if(text.size()>1024*1024)throw std::runtime_error("Runtime profile exceeds size limit");
    const auto path=preferences.parent_path()/"runtime-retrorun.cfg";
    // One supervised gaming session; retain one bounded derived profile, never
    // modify the user's base configuration or generate a file for every ROM.
    std::error_code ec;
    if(fs::is_regular_file(fs::symlink_status(path,ec)) && read(path)==text)return path;
    std::string temporary=path.string()+".XXXXXX";int fd=mkstemp(temporary.data());
    if(fd<0)throw std::runtime_error("Cannot create runtime profile");
    try{
        std::size_t done=0;
        while(done<text.size()){
            const auto n=write(fd,text.data()+done,text.size()-done);if(n<0 && errno==EINTR)continue;
            if(n<=0)throw std::runtime_error("Cannot write runtime profile");
            done+=static_cast<std::size_t>(n);
        }
        if(fsync(fd)!=0)throw std::runtime_error("Cannot sync runtime profile");
        if(close(fd)!=0){fd=-1;throw std::runtime_error("Cannot close runtime profile");}fd=-1;
        if(rename(temporary.c_str(),path.c_str())!=0)throw std::runtime_error("Cannot replace runtime profile");
    }catch(...){if(fd>=0)close(fd);unlink(temporary.c_str());throw;}
    return path;
}
