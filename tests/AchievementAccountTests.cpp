#include "AchievementAccount.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <iostream>
#include <sys/stat.h>
#include <unistd.h>

namespace fs=std::filesystem;
void require(bool condition,const char* message){if(!condition)throw std::runtime_error(message);}
template<class F>void fails(F action){bool failed=false;try{action();}catch(const std::exception&){failed=true;}require(failed,"Invalid account operation accepted");}
std::string read(const fs::path& path){std::ifstream input(path);return {std::istreambuf_iterator<char>(input),{}};}
int main(){
    const auto directory=fs::temp_directory_path()/("retrorun-account-"+std::to_string(getpid()));fs::create_directory(directory);
    try{
        const auto file=directory/"retrorun.cfg";
        const std::string original="# Keep this comment\nretrorun_aspect_ratio = 4:3\nretrorun_achievements_username = OldUser\nretrorun_achievements_token = OLD_TOKEN\nretrorun_achievements_password = OLD_PASSWORD\nretrorun_achievements_password = OLD_DUPLICATE\nretrorun_achievements_unofficial = true\n";
        std::ofstream(file)<<original;
        const auto invoke=[&](const std::string& operation,const std::string& secret="",achievement_account::Authenticate login={},const std::string& enabled="true"){
            pugi::xml_document result;std::istringstream input(secret);
            const std::map<std::string,std::string> args{{"--operation",operation},{"--config",file.string()},{"--enabled",enabled}};
            if(!login)login=[](const std::string&,const std::string&)->achievement_account::Login{throw std::runtime_error("Unexpected network request");};
            achievement_account::handle(result.append_child("systemResult"),args,input,login);std::ostringstream output;result.save(output);return output.str();
        };
        const auto status=invoke("achievements-status");require(status.find("OldUser")!=std::string::npos,"Account identity unavailable");
        require(status.find("encore=\"false\"")!=std::string::npos,"Absent Encore setting must default to OFF");
        require(status.find("OLD_TOKEN")==std::string::npos && status.find("OLD_PASSWORD")==std::string::npos,"Status leaked credentials");
        require(read(file)==original,"Status changed configuration");
        fails([&]{invoke("achievements-login","<account username='User' password='wrong'/>");});
        require(read(file)==original,"Failed login destroyed existing account");
        bool called=false;
        const auto good=invoke("achievements-login","<account username='User' password='pw&amp;quote'/>",[&](const std::string& user,const std::string& pass){called=true;require(user=="User" && pass=="pw&quote","Secret IPC escaping failed");return achievement_account::Login{"User","NEW_TOKEN"};});
        require(called && good.find("NEW_TOKEN")==std::string::npos,"Login was skipped or token leaked to UI");
        const auto saved=read(file);require(saved.find("NEW_TOKEN")!=std::string::npos && saved.find("OLD_PASSWORD")==std::string::npos && saved.find("OLD_DUPLICATE")==std::string::npos,"Password was retained after token authentication");
        require(saved.find("# Keep this comment")!=std::string::npos && saved.find("retrorun_aspect_ratio = 4:3")!=std::string::npos && saved.find("retrorun_achievements_unofficial = true")!=std::string::npos,"Unrelated configuration was modified");
        struct stat info{};require(!stat(file.c_str(),&info) && (info.st_mode&0777)==0600,"Account configuration must be private");
        require(achievement_account::parseLogin("{\"Success\":true,\"User\":\"User\",\"Token\":\"TOKEN\"}").token=="TOKEN","Existing rcheevos login parser failed");
        for(const auto* invalid:{"not JSON","{\"Success\":false,\"Error\":\"Wrong password\"}","{\"Success\":true,\"User\":\"User\"}"})fails([&]{achievement_account::parseLogin(invalid);});
        try{achievement_account::loginResponse(401,"{\"Success\":false}");throw std::runtime_error("HTTP401 accepted");}
        catch(const std::runtime_error& error){require(std::string(error.what())=="RetroAchievements sign-in failed; check account details","HTTP401 was misreported as network failure");}
        for(long status:{403,429,500})fails([&]{achievement_account::loginResponse(status,"{}");});
        fails([&]{invoke("achievements-login","<account username='User' password='pw'/>",[&](const std::string&,const std::string&){std::ofstream(file)<<"retrorun_volume = 42\n";return achievement_account::Login{"User","NEW_TOKEN"};});});
        require(read(file)=="retrorun_volume = 42\n","Concurrent settings update was overwritten");
        const auto encore=invoke("achievements-encore");
        require(encore.find("encore=\"true\"")!=std::string::npos && read(file).find("retrorun_achievements_encore = true")!=std::string::npos,"Encore setting was not persisted");
        require(invoke("achievements-status").find("encore=\"true\"")!=std::string::npos,"Encore status was not preserved");
        require(read(file).find("retrorun_volume = 42")!=std::string::npos,"Encore changed unrelated runtime settings");
        const auto disabled=invoke("achievements-encore","",{},"false");
        require(disabled.find("encore=\"false\"")!=std::string::npos && read(file).find("retrorun_achievements_encore = false")!=std::string::npos,"Encore setting could not be disabled");
        const auto beforeInvalid=read(file);
        fails([&]{invoke("achievements-encore","",{},"invalid");});
        require(read(file)==beforeInvalid,"Invalid Encore value changed configuration");
        invoke("achievements-encore");
        invoke("achievements-logout");require(read(file).find("NEW_TOKEN")==std::string::npos,"Sign-out retained token");
        require(invoke("achievements-status").find("encore=\"true\"")!=std::string::npos,"Sign-out unexpectedly reset Encore preference");
        fails([&]{invoke("achievements-enable");});
        fs::remove_all(directory);std::cout<<"Account auth parsing, secret IPC, atomic config, token-only storage and logout passed\n";
    }catch(const std::exception& error){fs::remove_all(directory);std::cerr<<error.what()<<'\n';return 1;}
}
