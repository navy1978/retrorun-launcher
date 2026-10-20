#include "platform/LogReader.h"
#include "config/RetroRunDiagnostics.h"
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <sys/stat.h>
#include <unistd.h>

namespace fs=std::filesystem;
void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
void put(const fs::path& path,const std::string& text){std::ofstream(path,std::ios::binary)<<text;}
std::string get(const fs::path& path){std::ifstream f(path,std::ios::binary);return {std::istreambuf_iterator<char>(f),{}};}
int main(){
    const auto root=fs::temp_directory_path()/("retrorun-log-tests-"+std::to_string(getpid()));
    fs::create_directories(root);struct Cleanup{fs::path p;~Cleanup(){std::error_code e;fs::remove_all(p,e);}} cleanup{root};
    try{
        const auto file=root/"game.log";
        {std::ofstream out(file,std::ios::binary);out.seekp(512*1024*1024);out<<"last game marker\n";}
        LogReader reader;reader.openFile(file);auto tail=reader.latest();
        require(tail.error.empty() && tail.older && !tail.newer && tail.text.size()<=LogReader::pageBytes && tail.text.find("last game marker")!=std::string::npos,"Large log tail was not bounded or did not show newest bytes");
        const auto older=reader.older();require(older.older && older.newer,"Older file page boundaries wrong");
        require(reader.newer().text==tail.text,"Newer file page did not return to same tail");
        put(file,"shortened\n");require(reader.older().text=="shortened\n","Truncation did not reset reader safely");
        fs::rename(file,root/"previous.log");put(file,"rotated\n");require(reader.older().text=="rotated\n","Rotation did not reopen the new file");
        std::string hostile="plain\x1b[31m red\x1b[0m";hostile.push_back('\0');hostile+="ignored";put(file,hostile);
        const auto cleaned=reader.latest().text;require(cleaned.find('\x1b')==std::string::npos && cleaned.find('\0')==std::string::npos && cleaned.find("red")!=std::string::npos,"Terminal control data leaked into UI text");
        reader.openFile(root/"absent.log");require(!reader.latest().error.empty(),"Missing log invented content");
        fs::create_symlink(file,root/"link.log");reader.openFile(root/"link.log");require(!reader.latest().error.empty(),"Log reader followed a symlink");
        mkfifo((root/"pipe.log").c_str(),0600);reader.openFile(root/"pipe.log");require(!reader.latest().error.empty(),"FIFO accepted as a regular log");
        reader.openSystem();const auto system=reader.latest();require(system.text.size()<LogReader::pageBytes+8192,"Journal page exceeds bounded output");reader.close();reader.close();
        const auto cfg=root/"retrorun.cfg";
        put(cfg,"# keep comment\nretrorun_log_level = ERROR\ncustom_core_option = untouched\nretrorun_log_level=ERROR\n");chmod(cfg.c_str(),0600);
        auto settings=RetroRunDiagnostics::load(cfg);require(settings.level=="ERROR" && !settings.fileLogging,"Default diagnostics values wrong");
        RetroRunDiagnostics::setLevel(cfg,"DEBUG");RetroRunDiagnostics::setFileLogging(cfg,true);
        settings=RetroRunDiagnostics::load(cfg);require(settings.level=="DEBUG" && settings.fileLogging,"Verified RetroRun keys not persisted");
        const auto text=get(cfg);require(text.find("# keep comment\n")!=std::string::npos && text.find("custom_core_option = untouched\n")!=std::string::npos,"Log change removed unrelated settings/comments");
        struct stat mode{};stat(cfg.c_str(),&mode);require((mode.st_mode&0777)==0600,"Config permissions changed");
        bool rejected=false;try{RetroRunDiagnostics::setLevel(cfg,"TRACE");}catch(...){rejected=true;}require(rejected && get(cfg)==text,"Unknown log level rewrote config");
        fs::create_symlink(cfg,root/"linked.cfg");RetroRunDiagnostics::setLevel(root/"linked.cfg","ERROR");require(fs::is_symlink(root/"linked.cfg") && RetroRunDiagnostics::load(cfg).level=="ERROR","Setting change replaced config symlink instead of its target");
        RetroRunDiagnostics::setFileLogging(cfg,false);require(!RetroRunDiagnostics::load(cfg).fileLogging,"Cannot disable game logging");
        rejected=false;try{RetroRunDiagnostics::setLevel(root/"missing.cfg","ERROR");}catch(...){rejected=true;}require(rejected && !fs::exists(root/"missing.cfg"),"Missing runtime configuration must not be invented");
        std::cout<<"Bounded tail/history, truncation/rotation, journal availability and atomic diagnostics settings passed\n";
    }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
