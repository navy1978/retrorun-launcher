// Developer probe for trusted cores. Default mode never initializes a core.
// Explicit --init-only / --test-content permit isolated initialization/loading, never frames.
#include "libretro.h"
#include <pugixml.hpp>
#include <dlfcn.h>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>
#include <cstring>
#include <cstdarg>
#include <cstdlib>
#include <unistd.h>
#include <sys/stat.h>
#include <vector>
#include <fstream>

namespace fs=std::filesystem;
namespace {
pugi::xml_document document;
pugi::xml_node root;
int optionCount=0;
std::string callbackError;
std::string contentDirectory;
struct TemporaryDirectory {
    fs::path path;
    const fs::path previous=fs::current_path();
    TemporaryDirectory(){
        auto pattern=(fs::temp_directory_path()/"retrorun-options-XXXXXX").string();
        char* created=mkdtemp(pattern.data());
        if(!created)throw std::runtime_error("Cannot create isolated content directory");
        path=created;
    }
    ~TemporaryDirectory(){
        std::error_code error;fs::current_path(previous,error);
        contentDirectory.clear();fs::remove_all(path,error);
    }
};
std::string bounded(const char* value){
    if(!value)return {};
    const auto size=strnlen(value,4097);
    if(size>4096)throw std::runtime_error("Core option string limit exceeded");
    return {value,size};
}
pugi::xml_node option(const char* key,const char* label,const char* value){
    if(++optionCount>512)throw std::runtime_error("Core option count limit exceeded");
    auto item=root.append_child("option");item.append_attribute("key")=bounded(key).c_str();
    item.append_attribute("label")=bounded(label).c_str();item.append_attribute("default")=bounded(value).c_str();return item;
}
template<class Definition> bool definitions(const Definition* options){
    if(!options)return false;
    for(auto item=options;item->key;++item){
        auto node=option(item->key,item->desc,item->default_value);
        if(item->info && *item->info)node.append_attribute("description")=bounded(item->info).c_str();
        for(unsigned i=0;i<RETRO_NUM_CORE_OPTION_VALUES_MAX && item->values[i].value;++i){
            auto value=node.append_child("value");value.append_attribute("id")=bounded(item->values[i].value).c_str();
            value.append_attribute("label")=bounded(item->values[i].label?item->values[i].label:item->values[i].value).c_str();
        }
    }
    return true;
}
bool categories(const retro_core_options_v2* options){
    if(!options)return false;
    const bool result=definitions(options->definitions);
    if(options->categories)for(auto node:root.children("option"))
        for(auto item=options->definitions;item && item->key;++item)
            if(item->category_key && std::strcmp(item->key,node.attribute("key").value())==0)
                for(auto category=options->categories;category->key;++category)
                    if(std::strcmp(category->key,item->category_key)==0){node.append_attribute("category")=bounded(category->desc?category->desc:category->key).c_str();break;}
    return result;
}
void discardLog(enum retro_log_level,const char*,...){ }
bool environmentImpl(unsigned command,void* data){
    if(!data)return false;
    switch(command){
    case RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION:*static_cast<unsigned*>(data)=std::getenv("RETRORUN_PROBE_OPTIONS_V2")?2:1;return true;
    case RETRO_ENVIRONMENT_GET_LANGUAGE:*static_cast<unsigned*>(data)=RETRO_LANGUAGE_ENGLISH;return true;
    case RETRO_ENVIRONMENT_GET_LOG_INTERFACE:static_cast<retro_log_callback*>(data)->log=discardLog;return true;
    case RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY:
    case RETRO_ENVIRONMENT_GET_CORE_ASSETS_DIRECTORY:
        if(contentDirectory.empty())return false;
        *static_cast<const char**>(data)=contentDirectory.c_str();return true;
    case RETRO_ENVIRONMENT_GET_VARIABLE:{
        auto* variable=static_cast<retro_variable*>(data);variable->value=nullptr;
        if(!variable->key)return false;
        for(auto item:root.children("option"))if(std::strcmp(item.attribute("key").value(),variable->key)==0){
            variable->value=item.attribute("default").value();return true;
        }
        return false;
    }
    case RETRO_ENVIRONMENT_GET_VARIABLE_UPDATE:*static_cast<bool*>(data)=false;return true;
    case RETRO_ENVIRONMENT_GET_CAN_DUPE:*static_cast<bool*>(data)=true;return true;
    case RETRO_ENVIRONMENT_SET_PIXEL_FORMAT:return !contentDirectory.empty();
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2:return categories(static_cast<retro_core_options_v2*>(data));
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2_INTL:return categories(static_cast<retro_core_options_v2_intl*>(data)->us);
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS:return definitions(static_cast<retro_core_option_definition*>(data));
    case RETRO_ENVIRONMENT_SET_CORE_OPTIONS_INTL:return definitions(static_cast<retro_core_options_intl*>(data)->us);
    case RETRO_ENVIRONMENT_SET_VARIABLES:{
        const auto* variables=static_cast<retro_variable*>(data);
        for(auto item=variables;item->key;++item){
            const auto raw=bounded(item->value);const auto separator=raw.find(';');if(separator==std::string::npos)continue;
            auto values=raw.substr(separator+1);const auto begin=values.find_first_not_of(" \t");if(begin==std::string::npos)continue;values.erase(0,begin);
            auto node=option(item->key,raw.substr(0,separator).c_str(),values.substr(0,values.find('|')).c_str());
            int count=0;
            while(!values.empty()){
                if(++count>128)throw std::runtime_error("Core option values limit exceeded");
                const auto end=values.find('|');const auto value=values.substr(0,end);
                auto choice=node.append_child("value");choice.append_attribute("id")=value.c_str();choice.append_attribute("label")=value.c_str();
                if(end==std::string::npos)break;
                values.erase(0,end+1);
            }
        }return true;
    }
    default:return false;
    }
}
bool environment(unsigned command,void* data)noexcept{
    try{return environmentImpl(command,data);}
    catch(const std::exception& error){callbackError=error.what();return false;}
}
template<class Function> Function entry(void* library,const char* name){
    auto result=reinterpret_cast<Function>(dlsym(library,name));
    if(!result)throw std::runtime_error(std::string("Missing libretro entry point: ")+name);
    return result;
}
void video(const void*,unsigned,unsigned,size_t){}
void audio(int16_t,int16_t){}
size_t audioBatch(const int16_t*,size_t frames){return frames;}
void inputPoll(){}
int16_t inputState(unsigned,unsigned,unsigned,unsigned){return 0;}
void captureWithInitialization(void* library){
    TemporaryDirectory temporary;
    fs::current_path(temporary.path);
    contentDirectory=temporary.path.string();
    entry<void(*)(retro_video_refresh_t)>(library,"retro_set_video_refresh")(video);
    entry<void(*)(retro_audio_sample_t)>(library,"retro_set_audio_sample")(audio);
    entry<void(*)(retro_audio_sample_batch_t)>(library,"retro_set_audio_sample_batch")(audioBatch);
    entry<void(*)(retro_input_poll_t)>(library,"retro_set_input_poll")(inputPoll);
    entry<void(*)(retro_input_state_t)>(library,"retro_set_input_state")(inputState);
    const auto deinit=entry<void(*)()>(library,"retro_deinit");
    entry<void(*)()>(library,"retro_init")();
    deinit();
    root.append_attribute("capture")="init-only";
}
void captureWithContent(void* library,const retro_system_info& system,const fs::path& source){
    if(!fs::is_regular_file(source) || fs::file_size(source)==0 || fs::file_size(source)>16*1024*1024)
        throw std::runtime_error("Developer test content must be a regular file between 1 byte and 16 MiB");
    TemporaryDirectory temporary;
    const auto content=temporary.path/("test"+source.extension().string());
    fs::copy_file(source,content);
    // All core directory requests and relative writes stay in disposable storage.
    fs::current_path(temporary.path);
    contentDirectory=temporary.path.string();
    const auto init=entry<void(*)()>(library,"retro_init");
    const auto deinit=entry<void(*)()>(library,"retro_deinit");
    const auto load=entry<bool(*)(const retro_game_info*)>(library,"retro_load_game");
    const auto unload=entry<void(*)()>(library,"retro_unload_game");
    entry<void(*)(retro_video_refresh_t)>(library,"retro_set_video_refresh")(video);
    entry<void(*)(retro_audio_sample_t)>(library,"retro_set_audio_sample")(audio);
    entry<void(*)(retro_audio_sample_batch_t)>(library,"retro_set_audio_sample_batch")(audioBatch);
    entry<void(*)(retro_input_poll_t)>(library,"retro_set_input_poll")(inputPoll);
    entry<void(*)(retro_input_state_t)>(library,"retro_set_input_state")(inputState);
    std::vector<char> bytes;
    if(!system.need_fullpath){
        std::ifstream stream(content,std::ios::binary);
        bytes.assign(std::istreambuf_iterator<char>(stream),{});
        if(!stream.eof() && stream.fail())throw std::runtime_error("Cannot read developer test content");
    }
    const auto filename=content.string();
    retro_game_info game{filename.c_str(),system.need_fullpath?nullptr:bytes.data(),bytes.size(),nullptr};
    init();if(!callbackError.empty())throw std::runtime_error(callbackError);
    const bool loaded=load(&game);
    if(loaded)unload();
    deinit();
    if(!loaded)throw std::runtime_error("Core rejected developer test content");
    root.append_attribute("capture")="test-content";
}
}
int main(int argc,char** argv){
    if(argc!=3 && !(argc==4 && std::strcmp(argv[3],"--init-only")==0) && !(argc==5 && std::strcmp(argv[3],"--test-content")==0)){
        std::cerr<<"Usage: retrorun-core-options-probe TRUSTED_CORE.so OUTPUT.xml [--init-only | --test-content ORIGINAL_TEST_ROM]\n";return 2;
    }
    alarm(3);
    try{
        const auto path=fs::absolute(argv[1]);
        const auto output=fs::absolute(argv[2]);
        const auto content=argc==5?fs::absolute(argv[4]):fs::path{};
        root=document.append_child("coreOptions");root.append_attribute("core")=path.filename().c_str();
        struct stat info{};if(stat(path.c_str(),&info)!=0 || !S_ISREG(info.st_mode))throw std::runtime_error("Invalid core file");
        root.append_attribute("bytes")=static_cast<unsigned long long>(info.st_size);
#ifdef __APPLE__
        const auto time=info.st_mtimespec;
#else
        const auto time=info.st_mtim;
#endif
        root.append_attribute("modified")=std::to_string(static_cast<long long>(time.tv_sec)*1000000000+time.tv_nsec).c_str();
        void* library=dlopen(path.c_str(),RTLD_LAZY|RTLD_LOCAL);
        if(!library)throw std::runtime_error(dlerror());
        const auto setEnvironment=reinterpret_cast<void(*)(retro_environment_t)>(dlsym(library,"retro_set_environment"));
        const auto getInfo=reinterpret_cast<void(*)(retro_system_info*)>(dlsym(library,"retro_get_system_info"));
        if(!setEnvironment || !getInfo)throw std::runtime_error("Missing libretro metadata entry points");
        retro_system_info system{};getInfo(&system);
        root.append_attribute("extensions")=bounded(system.valid_extensions).c_str();
        root.append_attribute("needFullpath")=system.need_fullpath;root.append_attribute("blockExtract")=system.block_extract;
        root.append_attribute("library")=bounded(system.library_name).c_str();root.append_attribute("version")=bounded(system.library_version).c_str();
        setEnvironment(environment);
        if(argc==4)captureWithInitialization(library);
        if(argc==5)captureWithContent(library,system,content);
        if(!callbackError.empty())throw std::runtime_error(callbackError);
        if(!optionCount)throw std::runtime_error("Core did not publish options in the selected capture mode");
        if(!document.save_file(output.c_str()))throw std::runtime_error("Cannot write core metadata");
        dlclose(library);alarm(0);
        std::cout<<path.filename().string()<<": "<<optionCount<<" options\n";return 0;
    }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
