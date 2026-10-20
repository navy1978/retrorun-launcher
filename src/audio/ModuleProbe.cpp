#include <xmp.h>
#include <array>
#include <filesystem>
#include <iostream>

// Explicit decoder check only: never opens audio or runs with the launcher.
int main(int argc,char** argv)
{
    if (argc!=2) { std::cerr<<"Usage: retrorun-module-probe <module>\n";return 2; }
    std::error_code error;
    const auto size=std::filesystem::file_size(argv[1],error);
    if (error || size>16*1024*1024) { std::cerr<<"Module missing or too large\n";return 1; }
    auto context=xmp_create_context();
    if (!context) return 1;
    if (xmp_load_module(context,argv[1])!=0) { xmp_free_context(context);std::cerr<<"Invalid or unsupported module\n";return 1; }
    if (xmp_start_player(context,48000,0)!=0) { xmp_release_module(context);xmp_free_context(context);return 1; }
    std::array<short,4096> samples{};
    const int result=xmp_play_buffer(context,samples.data(),sizeof(samples),1);
    bool audible=false;for (auto sample:samples) audible=audible || sample!=0;
    xmp_module_info info{};xmp_get_module_info(context,&info);
    std::cout<<"libxmp-lite "<<xmp_version<<" | "<<info.mod->type<<" | decoded="<<samples.size()<<" samples | nonzero="<<audible<<'\n';
    xmp_end_player(context);xmp_release_module(context);xmp_free_context(context);
    return result==0?0:1;
}
