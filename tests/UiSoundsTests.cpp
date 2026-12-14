#include "audio/UiSounds.h"
#include "audio/UiSoundGain.h"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <cstring>
#include <stdexcept>
#include <unistd.h>

void require(bool value,const char* message) { if (!value) throw std::runtime_error(message); }
int main(int argc,char** argv) {
    namespace fs=std::filesystem;
    const auto directory=fs::temp_directory_path()/("retrorun-ui-sounds-"+std::to_string(getpid()));
    struct Cleanup { fs::path path;~Cleanup(){std::error_code e;fs::remove_all(path,e);} } cleanup{directory};
    try {
        AudioFade fade;
        std::int16_t samples[]={30000,-30000,30000,-30000,30000,-30000,30000,-30000,30000,-30000};
        fade.start(4);fade.apply(samples,2);fade.apply(samples+4,3);
        require(samples[0]==30000 && samples[1]==-30000 && samples[2]==22500 &&
                samples[4]==15000 && samples[6]==7500 && samples[8]==0 && fade.finished(),
                "Fade must reach silence with equal stereo gain across callback boundaries");
        fade.cancel();samples[0]=1234;samples[1]=-1234;fade.apply(samples,1);
        require(samples[0]==1234 && samples[1]==-1234 && !fade.finished(),"Cancelled fade must restore playback");
        AudioAttack attack;std::int16_t incoming[]={12000,12000,12000,12000,12000,12000,12000,12000,12000,12000};
        attack.start(4,-12000,0);attack.apply(incoming,2);attack.apply(incoming+4,3);
        require(incoming[0]==-12000 && incoming[1]==0 && incoming[2]==-6000 && incoming[3]==3000 && incoming[4]==0 && incoming[6]==6000 && incoming[8]==12000,
            "Cue replacement must ramp from previous output across callbacks without swapping channels");
        require(argc==2,"Missing sound fixtures");fs::create_directory(directory);
        for (const char* file:{"navigation-select-tick.wav","button-beep-tap.wav","navigation-menu-select.wav"}) fs::copy_file(fs::path(argv[1])/file,directory/file);
        SDL_setenv("SDL_AUDIODRIVER","dummy",0); // An explicit ALSA setting permits hardware checks.
        require(SDL_Init(0)==0,"SDL init failed");
        UiSounds sounds;sounds.initialize(directory);
        require(sounds.setEnabled(false) && !sounds.available() && SDL_WasInit(SDL_INIT_AUDIO)==0,"Disabled sounds must not initialize audio");
        require(!sounds.play(UiSounds::Cue::Navigation),"Disabled audio accepted a cue");
        require(sounds.setEnabled(true) && sounds.available(),"Theme WAVs/device failed to load");
        for(const auto cue:{UiSounds::Cue::Navigation,UiSounds::Cue::Button,UiSounds::Cue::Startup}){
            const auto& pcm=sounds.clip(cue);
            require(pcm.size()>=8 && pcm[0]==0 && pcm[1]==0 && pcm[2]==0 && pcm[3]==0 &&
                pcm[pcm.size()-1]==0 && pcm[pcm.size()-2]==0 && pcm[pcm.size()-3]==0 && pcm[pcm.size()-4]==0,
                "Cached clips must begin and end at silence to avoid edge clicks");
        }
        require(sounds.play(UiSounds::Cue::Navigation) && sounds.playing(),"Navigation sound failed");
        for (const char* file:{"navigation-select-tick.wav","button-beep-tap.wav","navigation-menu-select.wav"}) fs::remove(directory/file);
        require(sounds.play(UiSounds::Cue::Button),"Button sound was not cached");
        SDL_Delay(350);sounds.update();require(!sounds.playing(),"Finished cue did not become idle");
        require(sounds.play(UiSounds::Cue::Startup),"Fade fixture failed");
        sounds.fadeOut(50);SDL_Delay(180);sounds.update();
        require(!sounds.playing(),"Fade must end a long UI clip after reaching silence");
        require(sounds.play(UiSounds::Cue::Startup),"Cancel fixture failed");
        sounds.fadeOut(50);sounds.cancelFade();SDL_Delay(180);sounds.update();
        require(sounds.playing(),"Cancelled fade must preserve the playing clip");
        sounds.suspend();require(!sounds.available() && sounds.enabled(),"Suspend must release audio and retain preference");
        sounds.resume();require(sounds.available() && sounds.play(UiSounds::Cue::Button),"Resume failed without source files (cache lost)");
        sounds.stop();require(!sounds.playing(),"Explicit stop failed");
        require(sounds.play(UiSounds::Cue::Startup),"Startup sound not cached");
        require(sounds.setEnabled(false) && !sounds.available(),"OFF must close audio device");
        sounds.shutdown();sounds.shutdown();require(SDL_WasInit(SDL_INIT_AUDIO)==0,"Audio subsystem not released");
        { std::ofstream out(directory/"navigation-select-tick.wav");out<<"invalid WAV"; }
        UiSounds bad;bad.initialize(directory);
        require(!bad.setEnabled(true) && !bad.play(UiSounds::Cue::Navigation),"Corrupt sound must fail safely");
        bad.shutdown();
        // Preserve signed PCM during cached fades, especially negative samples.
        for(const char* name:{"navigation-select-tick.wav","button-beep-tap.wav","navigation-menu-select.wav"}){
            std::ofstream out(directory/name,std::ios::binary);
            const auto u16=[&](unsigned v){out.put(char(v));out.put(char(v>>8));};
            const auto u32=[&](unsigned v){u16(v);u16(v>>16);};
            out.write("RIFF",4);u32(36+960*4);out.write("WAVEfmt ",8);u32(16);u16(1);u16(2);u32(48000);u32(192000);u16(4);u16(16);
            out.write("data",4);u32(960*4);for(int frame=0;frame<960;++frame){u16(static_cast<Uint16>(-12000));u16(12000);}
        }
        UiSounds signedPcm;signedPcm.initialize(directory);require(signedPcm.setEnabled(true),"Signed fade fixture unavailable");
        const auto& pcm=signedPcm.clip(UiSounds::Cue::Navigation);
        const auto sample=[&](unsigned frame,unsigned channel){Sint16 value;std::memcpy(&value,pcm.data()+frame*4+channel*2,2);return value;};
        require(sample(0,0)==0 && sample(120,0)==-6000 && sample(120,1)==6000 && sample(240,0)==-12000 && sample(839,0)==-6000,
                "Edge fades must preserve signed PCM and equal stereo gain");
        auto quiet=pcm;
        applyUiSoundGain(quiet.data(),quiet.size(),uiSoundGain(5));
        Sint16 sampleAtFive=0;
        std::memcpy(&sampleAtFive,quiet.data()+240*4,sizeof sampleAtFive);
        require(sampleAtFive==-30 && uiSoundGain(1)>0 && uiSoundGain(0)==0,
                "Low effect settings must preserve attenuation and distinct mute");
        signedPcm.shutdown();SDL_Quit();
        std::cout<<"Cached UI sounds, idle pause, OFF, suspend/resume and corrupt WAV passed\n";
    } catch (const std::exception& error) { std::cerr<<error.what()<<": "<<SDL_GetError()<<'\n';return 1; }
}
