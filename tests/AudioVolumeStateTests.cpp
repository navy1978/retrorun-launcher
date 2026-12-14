#include "AudioVolumeState.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
int main(){
    const auto dir=std::filesystem::temp_directory_path()/("retrorun-audio-state-"+std::to_string(getpid()));
    std::filesystem::create_directory(dir);const auto state=dir/"volume";
    const auto check=[](bool value){if(!value)throw std::runtime_error("Audio level persistence failed");};
    try{
        check(audio_volume::remembered(state)==90);
        audio_volume::remember(state,73);check(audio_volume::remembered(state)==73);
        audio_volume::remember(state,0);check(audio_volume::remembered(state)==73);
        audio_volume::remember(state,142,237);check(audio_volume::remembered(state,237)==142);
        struct stat st{};check(stat(state.c_str(),&st)==0 && (st.st_mode&0777)==0600);
        std::ofstream(state)<<"999\n";check(audio_volume::remembered(state)==90);
        std::ofstream(state)<<"bad\n";check(audio_volume::remembered(state)==90);
        std::filesystem::remove(state);const auto target=dir/"target";std::ofstream(target)<<"80\n";
        std::filesystem::create_symlink(target,state);check(audio_volume::remembered(state)==90);
        audio_volume::remember(state,60);check(audio_volume::remembered(state)==60 && audio_volume::remembered(target)==80);
        const auto master=dir/"audio-master.state";
        audio_volume::remember(master,0,100,0);
        std::ifstream current(master);
        int level=-1;current>>level;check(level==0);
        check(audio_volume::remembered(state)==60);
        for(const auto& entry:std::filesystem::directory_iterator(dir))check(entry.path().filename().string().find(".tmp-")==std::string::npos);
        std::filesystem::remove_all(dir);std::cout<<"Audio restore level, corruption, permissions and symlink isolation passed\n";
    }catch(const std::exception& e){std::filesystem::remove_all(dir);std::cerr<<e.what()<<'\n';return 1;}
}
