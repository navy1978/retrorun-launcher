#include "config/LauncherSettings.h"
#include <pugixml.hpp>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>

static void require(bool condition,const char* message) {
    if (!condition) throw std::runtime_error(message);
}
int main() {
    namespace fs=std::filesystem;
    const auto directory=fs::temp_directory_path()/("retrorun-settings-"+std::to_string(getpid()));
    struct Cleanup { fs::path path; ~Cleanup(){std::error_code e;fs::remove_all(path,e);} } cleanup{directory};
    try {
        const auto path=directory/"config/launcher.xml";
        require(!LauncherSettings::load(path).systemAnimations,"Default must allow static idle");
        require(LauncherSettings::load(path,true).systemAnimations,"Missing file must use requested fallback");
        LauncherSettings{false}.save(path);
        require(!LauncherSettings::load(path,true).systemAnimations,"Saved OFF must override environment fallback");
        { std::ofstream out(path);out << "<launcher><future keep='yes'>retained</future><systemAnimations>false</systemAnimations></launcher>"; }
        LauncherSettings{true}.save(path);
        require(LauncherSettings::load(path).systemAnimations,"Enabled state did not survive reload");
        pugi::xml_document document;require(document.load_file(path.c_str()),"Saved XML invalid");
        require(std::string(document.child("launcher").child("future").child_value())=="retained" &&
                document.child("launcher").child("future").attribute("keep").as_bool(),"Other settings lost");
        { std::ofstream out(path);out << "broken XML"; }
        bool rejected=false;
        try {LauncherSettings{false}.save(path);}catch(const std::exception&){rejected=true;}
        require(rejected,"Invalid existing settings must not be overwritten");
        std::ifstream in(path);std::string bytes((std::istreambuf_iterator<char>(in)),{});
        require(bytes=="broken XML","Failed save destroyed existing file");
        { std::ofstream out(path);out << "<launcher><systemAnimations>invalid</systemAnimations></launcher>"; }
        rejected=false;try{LauncherSettings::load(path);}catch(const std::exception&){rejected=true;}
        require(rejected,"Invalid setting must not silently enable effects");
        std::cout << "Settings reload, precedence, preserved XML and failed-write protection passed\n";
    }catch(const std::exception& error){std::cerr << error.what() << '\n';return 1;}
}
