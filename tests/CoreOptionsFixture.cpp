#include "libretro.h"
#include <cstdlib>
#include <unistd.h>
#include <cstring>
namespace {
retro_environment_t environment=nullptr;
bool initialized=false,loaded=false;
void publish(){
    if(std::getenv("RETRORUN_PROBE_OPTIONS_V2")){
        static retro_core_option_v2_category categories[]={{"video","Picture","Video settings"},{}};
        static retro_core_option_v2_definition definitions[]={
            {"fixture_quality","Quality",nullptr,"Test only",nullptr,"video",{{"fast","Fast"},{"accurate","Accurate"}},"accurate"},{}
        };
        static retro_core_options_v2 options={categories,definitions};
        environment(RETRO_ENVIRONMENT_SET_CORE_OPTIONS_V2,&options);return;
    }
    static const retro_core_option_definition definitions[]={
        {"fixture_quality","Quality","Test only",{{"fast","Fast"},{"accurate","Accurate"}},"accurate"},{}
    };
    environment(RETRO_ENVIRONMENT_SET_CORE_OPTIONS,const_cast<retro_core_option_definition*>(definitions));
}
}
extern "C" {
void retro_get_system_info(retro_system_info* info){*info={"Fixture core","1.0","fixture",false,false};}
void retro_set_environment(retro_environment_t callback){
    environment=callback;
    if(std::getenv("RETRORUN_PROBE_TEST_HANG"))sleep(5);
    unsigned version=0;if(!callback(RETRO_ENVIRONMENT_GET_CORE_OPTIONS_VERSION,&version) || version!=(std::getenv("RETRORUN_PROBE_OPTIONS_V2")?2u:1u))std::abort();
    if(!std::getenv("RETRORUN_PROBE_TEST_CONTENT") && !std::getenv("RETRORUN_PROBE_TEST_INIT"))publish();
}
void retro_init(){
    if(!std::getenv("RETRORUN_PROBE_TEST_CONTENT") && !std::getenv("RETRORUN_PROBE_TEST_INIT"))std::abort();
    initialized=true;
    if(std::getenv("RETRORUN_PROBE_TEST_INIT")){
        const char* directory=nullptr;
        if(!environment(RETRO_ENVIRONMENT_GET_SYSTEM_DIRECTORY,&directory) || !directory || access(directory,W_OK))std::abort();
        publish();
    }
}
bool retro_load_game(const retro_game_info* game){
    if(!initialized || !game || !game->data || game->size!=4 || std::memcmp(game->data,"test",4))std::abort();
    const char* directory=nullptr;
    if(!environment(RETRO_ENVIRONMENT_GET_SAVE_DIRECTORY,&directory) || !directory || !std::strstr(game->path,directory))std::abort();
    publish();retro_variable value{"fixture_quality",nullptr};
    if(!environment(RETRO_ENVIRONMENT_GET_VARIABLE,&value) || std::strcmp(value.value,"accurate"))std::abort();
    loaded=true;return true;
}
void retro_unload_game(){if(!loaded)std::abort();loaded=false;}
void retro_deinit(){if(!initialized || loaded)std::abort();initialized=false;}
void retro_set_video_refresh(retro_video_refresh_t){}
void retro_set_audio_sample(retro_audio_sample_t){}
void retro_set_audio_sample_batch(retro_audio_sample_batch_t){}
void retro_set_input_poll(retro_input_poll_t){}
void retro_set_input_state(retro_input_state_t){}
void retro_run(){std::abort();}
}
