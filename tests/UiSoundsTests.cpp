#include "audio/UiSounds.h"
#include <filesystem>
#include <fstream>
#include <iostream>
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
        require(argc==2,"Missing sound fixtures");fs::create_directory(directory);
        for (const char* file:{"navigation-select-tick.wav","button-beep-tap.wav","navigation-menu-select.wav"}) fs::copy_file(fs::path(argv[1])/file,directory/file);
        SDL_setenv("SDL_AUDIODRIVER","dummy",0); // An explicit ALSA setting permits hardware checks.
        require(SDL_Init(0)==0,"SDL init failed");
        UiSounds sounds;sounds.initialize(directory);
        require(sounds.setEnabled(false) && !sounds.available() && SDL_WasInit(SDL_INIT_AUDIO)==0,"Disabled sounds must not initialize audio");
        require(!sounds.play(UiSounds::Cue::Navigation),"Disabled audio accepted a cue");
        require(sounds.setEnabled(true) && sounds.available(),"Theme WAVs/device failed to load");
        require(sounds.play(UiSounds::Cue::Navigation) && sounds.playing(),"Navigation sound failed");
        for (const char* file:{"navigation-select-tick.wav","button-beep-tap.wav","navigation-menu-select.wav"}) fs::remove(directory/file);
        require(sounds.play(UiSounds::Cue::Button),"Button sound was not cached");
        SDL_Delay(350);sounds.update();require(!sounds.playing(),"Audio device did not pause after playback");
        require(sounds.play(UiSounds::Cue::Startup),"Fade fixture failed");
        sounds.fadeOut(50);SDL_Delay(180);sounds.update();
        require(!sounds.playing(),"Fade must pause a long UI clip after reaching silence");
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
        bad.shutdown();SDL_Quit();
        std::cout<<"Cached UI sounds, idle pause, OFF, suspend/resume and corrupt WAV passed\n";
    } catch (const std::exception& error) { std::cerr<<error.what()<<": "<<SDL_GetError()<<'\n';return 1; }
}
