// Real client -> independently built backend, using disposable local files only.
#include "launch/ScrapeJob.h"
#include <pugixml.hpp>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>

namespace fs=std::filesystem;
static void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
static void put(const fs::path& file,const std::string& content){std::ofstream(file)<<content;}
int main(int argc,char** argv){
    const auto root=fs::temp_directory_path()/("retrorun client backend "+std::to_string(getpid()));
    struct Cleanup{fs::path path;~Cleanup(){std::error_code e;fs::remove_all(path,e);}} cleanup{root};
    try{
        require(argc==2,"Expected independently built backend executable");
        fs::create_directories(root/"gb");
        const auto config=root/"systems.cfg",xml=root/"gb/gamelist.xml",a=root/"gb/First game.gb",b=root/"gb/Second.gb";
        put(a,"abc");put(b,"abc");
        pugi::xml_document systems;auto system=systems.append_child("systemList").append_child("system");
        system.append_child("name").text()="gb";system.append_child("fullname").text()="Game Boy";
        system.append_child("path").text()=(root/"gb").c_str();system.append_child("extension").text()=".gb";
        system.append_child("command").text()="/bin/false";require(systems.save_file(config.c_str()),"Config fixture failed");
        put(xml,"<gameList><game><path>./First game.gb</path><name>First</name><favorite>true</favorite><playcount>17</playcount></game><game><path>./Second.gb</path><name>Second</name><playcount>9</playcount></game></gameList>");
        ScrapeJob job;
        const auto wait=[&]{for(int i=0;i<500 && job.running();++i){job.poll();usleep(10000);}require(!job.running(),"Backend did not finish");};
        require(job.start(argv[1],config,"gb",false,a.string(),true),"Client did not invoke backend for one game");wait();
        require(job.succeeded() && job.changedMetadata() && job.clearingMetadata(),"Client failed to acknowledge real backend result");
        pugi::xml_document metadata;require(metadata.load_file(xml.c_str()),"Backend XML invalid");
        auto first=metadata.child("gameList").child("game"),second=first.next_sibling("game");
        require(!first.child("name") && std::string(first.child_value("favorite"))=="true" &&
            std::string(first.child_value("playcount"))=="17" && std::string(second.child_value("name"))=="Second","Single operation lost data or escaped target");
        require(job.start(argv[1],config,"unknown",false,{},true),"Client failed to start invalid-system test");wait();
        require(!job.succeeded() && !job.changedMetadata(),"Backend error was reported as success");
        require(job.start(argv[1],config,"gb",false,{},true),"Client did not invoke system operation");wait();
        require(job.succeeded() && job.changedMetadata(),"System result was not acknowledged");
        require(metadata.load_file(xml.c_str()),"System clear XML invalid");
        second=metadata.child("gameList").child("game").next_sibling("game");
        require(!second.child("name") && std::string(second.child_value("playcount"))=="9","System operation lost statistics");
        require(job.start(argv[1],config,"gb",false,{},true),"No-op invocation failed");wait();
        require(job.succeeded() && !job.changedMetadata(),"No-op backend result must not force a library rescan");
        std::cout<<"Real client/backend contract, error status, targeted writes and no-op refresh passed\n";
    }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
