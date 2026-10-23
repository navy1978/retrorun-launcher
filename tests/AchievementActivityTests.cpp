#include "AchievementActivity.h"
#include "AchievementAccount.h"
#include <filesystem>
#include <fstream>
#include <sstream>
#include <stdexcept>
#include <iostream>
#include <unistd.h>
namespace fs=std::filesystem;
void require(bool value,const char* message){if(!value)throw std::runtime_error(message);}
template<class F>void fails(F action){bool failed=false;try{action();}catch(const std::exception&){failed=true;}require(failed,"Invalid request accepted");}
int main(){
 const auto dir=fs::temp_directory_path()/("ra-activity-"+std::to_string(getpid()));fs::create_directory(dir);
 try{
  const auto config=dir/"retrorun.cfg";std::ofstream(config)<<"retrorun_achievements_username = FixtureUser\nretrorun_achievements_token = FIXTURE_TOKEN\n";
  std::map<std::string,std::string> args{{"--operation","achievements-games"},{"--config",config.string()},{"--cache",(dir/"cache").string()},{"--offset","0"}};
  unsigned calls=0;
  const auto fetch=[&](const std::string& url,const std::string& body){
   ++calls;require(url.find("FIXTURE_TOKEN")==std::string::npos,"Credential leaked into URL");
   require(body.find("t=FIXTURE_TOKEN")!=std::string::npos,"Saved token not used");
   if(body.find("r=allprogress")!=std::string::npos){
    if(body.find("&c=1")!=std::string::npos)return std::string(R"({"Success":true,"Response":{"100":{"Achievements":3,"Unlocked":2,"UnlockedHardcore":1},"101":{"Achievements":9}}})");
    return std::string(R"({"Success":true,"Response":[]})");
   }
   if(body.find("r=gameinfolist")!=std::string::npos)return std::string(R"({"Success":true,"Response":[{"ID":100,"Title":"Fixture Game"}]})");
   if(body.find("r=patch")!=std::string::npos)return std::string(R"({"Success":true,"PatchData":{"Title":"Fixture Game","Achievements":[{"ID":1,"Title":"Soft","Description":"First challenge","Points":5,"Flags":3,"BadgeName":"00123"},{"ID":2,"Title":"Hard","Description":"Second challenge","Points":10,"Flags":3,"BadgeName":"00124"},{"ID":3,"Title":"Locked","Description":"Still to do","Points":25,"Flags":3,"BadgeName":"00125"},{"ID":4,"Title":"Unofficial","Flags":5}]}})");
   if(body.find("r=unlocks")!=std::string::npos)return body.find("&h=1")!=std::string::npos?std::string(R"({"Success":true,"UserUnlocks":[2]})"):std::string(R"({"Success":true,"UserUnlocks":[1,2]})");
   throw std::runtime_error("Unexpected network operation");
  };
  const auto invoke=[&](achievement_activity::Fetch get){pugi::xml_document d;auto r=d.append_child("systemResult");achievement_activity::handle(r,args,get);std::ostringstream out;d.save(out);return out.str();};
  auto result=invoke(fetch);pugi::xml_document games;require(games.load_string(result.c_str()),"Invalid XML result");auto root=games.child("systemResult");
  require(root.child("game").attribute("title").as_string()==std::string("Fixture Game") && !root.child("game").next_sibling("game"),"Unplayed games included or title missing");
  require(root.attribute("more").as_bool() && root.attribute("next").as_uint()==4 && calls==5,"Progress paging incorrect");
  const auto noNetwork=[](const std::string&,const std::string&)->std::string{throw std::runtime_error("Network unavailable");};
  require(invoke(noNetwork).find("cached=\"true\"")!=std::string::npos,"Fresh cache not reused");
  args["--refresh"]="true";require(invoke(noNetwork).find("offline=\"true\"")!=std::string::npos,"Offline cache not served");
  bool needsLogin=false;try{invoke([](const std::string&,const std::string&)->std::string{throw achievement_account::AuthenticationRequired("Expired session");});}catch(const achievement_account::AuthenticationRequired&){needsLogin=true;}
  require(needsLogin,"Expired authentication was incorrectly hidden by offline cache");args.erase("--refresh");
  args["--operation"]="achievements-trophies";args["--game"]="100";result=invoke(fetch);pugi::xml_document trophies;require(trophies.load_string(result.c_str()),"Invalid trophy reply");auto trophy=trophies.child("systemResult").child("trophy");
  require(trophy.attribute("unlocked").as_bool() && !trophy.attribute("hardcore").as_bool(),"Softcore unlock incorrect");trophy=trophy.next_sibling("trophy");
  require(trophy.attribute("unlocked").as_bool() && trophy.attribute("hardcore").as_bool(),"Hardcore unlock incorrect");trophy=trophy.next_sibling("trophy");
  require(!trophy.attribute("unlocked").as_bool() && std::string(trophy.attribute("badge").value())=="00125_lock" && !trophy.next_sibling("trophy"),"Locked/unofficial achievement handling incorrect");
  require(invoke(noNetwork).find("title=\"Fixture Game\"")!=std::string::npos,"Cached trophy title lost");
  args["--operation"]="achievements-badge";args["--badge"]="00125_lock";
  const auto badgeFetch=[](const std::string& url,const std::string& body){require(url=="https://media.retroachievements.org/Badge/00125_lock.png" && body.empty(),"Badge endpoint or authentication incorrect");return std::string("\211PNG\r\n\032\n",8)+std::string(24,'\0');};
  require(invoke(badgeFetch).find("00125_lock.png")!=std::string::npos,"Locked badge not downloaded");invoke(noNetwork);
  for(const char* invalid:{"../bad","1_lock.png","1?secret","0/1"}){args["--badge"]=invalid;fails([&]{invoke(fetch);});}
  args["--operation"]="achievements-games";args["--offset"]="999";fails([&]{invoke(fetch);});
  args["--offset"]="0";std::ofstream(config)<<"retrorun_achievements_username = FixtureUser\n";fails([&]{invoke(fetch);});
  require(result.find("FIXTURE_TOKEN")==std::string::npos && !fs::exists(config.string()+".web-api"),"Credential leaked or extra key required");
  fs::remove_all(dir);std::cout<<"Connect token activity, paging, locked/unlocked badges, cache, offline and secret isolation passed\n";
 }catch(const std::exception& e){fs::remove_all(dir);std::cerr<<e.what()<<'\n';return 1;}
}
