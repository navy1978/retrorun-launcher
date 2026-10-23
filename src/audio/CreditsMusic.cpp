#include "CreditsMusic.h"
#include "AudioFade.h"
#include <algorithm>
#include <atomic>
#include <cstring>
#ifdef RETRORUN_MODULE_AUDIO
#include <xmp.h>
#include <dlfcn.h>

struct CreditsMusic::Impl {
    void* library=nullptr;
    xmp_context context=nullptr;
    SDL_AudioDeviceID device=0;
    bool loaded=false,started=false,audio=false;
    std::atomic<bool> healthy{true};
    const std::vector<Uint8>* cue=nullptr;
    std::size_t cueOffset=0;
    AudioFade fade;
    AudioAttack attack;
    decltype(&xmp_create_context) create=nullptr;
    decltype(&xmp_free_context) destroy=nullptr;
    decltype(&xmp_load_module) load=nullptr;
    decltype(&xmp_release_module) release=nullptr;
    decltype(&xmp_start_player) begin=nullptr;
    decltype(&xmp_end_player) end=nullptr;
    decltype(&xmp_play_buffer) render=nullptr;
    ~Impl() {
        if (device) SDL_CloseAudioDevice(device); // Joins the callback before releasing its data.
        if (started) end(context);
        if (loaded) release(context);
        if (context) destroy(context);
        if (audio) SDL_QuitSubSystem(SDL_INIT_AUDIO);
        if (library) dlclose(library);
    }
    static void callback(void* data,Uint8* stream,int length) {
        auto& self=*static_cast<Impl*>(data);
        if (self.render(self.context,stream,length,0)<0) {
            std::memset(stream,0,length);self.healthy.store(false);
        }
        if (self.cue && self.cueOffset<self.cue->size()) {
            const auto size=std::min<std::size_t>(length,self.cue->size()-self.cueOffset);
            SDL_MixAudioFormat(stream,self.cue->data()+self.cueOffset,AUDIO_S16SYS,
                               static_cast<Uint32>(size),SDL_MIX_MAXVOLUME/2);
            self.cueOffset+=size;
        }
        self.attack.apply(reinterpret_cast<std::int16_t*>(stream),length/4);
        self.fade.apply(reinterpret_cast<std::int16_t*>(stream),length/4);
    }
};
#else
struct CreditsMusic::Impl {};
#endif

CreditsMusic::CreditsMusic()=default;
CreditsMusic::~CreditsMusic()=default;
void CreditsMusic::fadeOut(unsigned milliseconds)
{
#ifdef RETRORUN_MODULE_AUDIO
    if (!impl_) return;
    SDL_LockAudioDevice(impl_->device);impl_->fade.start(std::min(1000u,std::max(1u,milliseconds))*48);SDL_UnlockAudioDevice(impl_->device);
#else
    (void)milliseconds;
#endif
}
void CreditsMusic::cancelFade()
{
#ifdef RETRORUN_MODULE_AUDIO
    if (!impl_) return;
    SDL_LockAudioDevice(impl_->device);impl_->fade.cancel();SDL_UnlockAudioDevice(impl_->device);
#endif
}
void CreditsMusic::stop() { impl_.reset(); }
bool CreditsMusic::playing() const {
#ifdef RETRORUN_MODULE_AUDIO
    return impl_ && impl_->healthy.load();
#else
    return false;
#endif
}
bool CreditsMusic::start(const std::filesystem::path& module,const std::filesystem::path& libraryDirectory)
{
    stop();
#ifdef RETRORUN_MODULE_AUDIO
    std::error_code error;const auto size=std::filesystem::file_size(module,error);
    if (error || size>16*1024*1024) return false;
    auto player=std::make_unique<Impl>();
#ifdef __APPLE__
    constexpr const char* name="libxmp-lite.4.dylib";
#else
    constexpr const char* name="libxmp-lite.so.4";
#endif
    if (!libraryDirectory.empty()) player->library=dlopen((libraryDirectory/name).c_str(),RTLD_NOW|RTLD_LOCAL);
    if (!player->library) player->library=dlopen(name,RTLD_NOW|RTLD_LOCAL);
    if (!player->library) return false;
#define RR_XMP(member,symbol) player->member=reinterpret_cast<decltype(player->member)>(dlsym(player->library,#symbol));if (!player->member) return false
    RR_XMP(create,xmp_create_context);RR_XMP(destroy,xmp_free_context);
    RR_XMP(load,xmp_load_module);RR_XMP(release,xmp_release_module);
    RR_XMP(begin,xmp_start_player);RR_XMP(end,xmp_end_player);RR_XMP(render,xmp_play_buffer);
#undef RR_XMP
    player->context=player->create();
    if (!player->context || player->load(player->context,module.c_str())!=0) return false;
    player->loaded=true;
    if (player->begin(player->context,48000,0)!=0) return false;
    player->started=true;
    if (SDL_InitSubSystem(SDL_INIT_AUDIO)!=0) return false;
    player->audio=true;
    SDL_AudioSpec wanted{};wanted.freq=48000;wanted.format=AUDIO_S16SYS;wanted.channels=2;
    wanted.samples=1024;wanted.callback=Impl::callback;wanted.userdata=player.get();
    player->device=SDL_OpenAudioDevice(nullptr,0,&wanted,nullptr,0);
    if (!player->device) return false;
    player->attack.start(480);
    impl_=std::move(player);SDL_PauseAudioDevice(impl_->device,0);return true;
#else
    (void)module;(void)libraryDirectory;return false;
#endif
}
bool CreditsMusic::playCue(const std::vector<Uint8>& pcm)
{
#ifdef RETRORUN_MODULE_AUDIO
    if (!playing() || pcm.empty()) return false;
    SDL_LockAudioDevice(impl_->device);impl_->cue=&pcm;impl_->cueOffset=0;SDL_UnlockAudioDevice(impl_->device);
    return true;
#else
    (void)pcm;return false;
#endif
}
