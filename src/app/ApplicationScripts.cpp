#include "Application.h"
#include "i18n/Messages.h"
#include <sstream>
#include <unistd.h>
void Application::startScriptRequest(const std::string& operation){
 serviceJob_.stop();serviceOperation_=operation;utility_=Utility::ScriptBusy;
 optionsMenu_.openUtility(tr("SCRIPTS"),{tr(operation=="scripts-run"?"Running script...":"Loading scripts...")},false);
 if(operation=="scripts-run"&&scriptSelected_<scriptBundles_.size())scriptRoot_=scriptBundles_[scriptSelected_].root;
 std::vector<std::string> args{"--operation",operation,"--root",scriptRoot_.string()};
 if(operation=="scripts-run"){
  if(scriptSelected_>=scriptBundles_.size()){openScripts();return;}
  const auto& script=scriptBundles_[scriptSelected_];args.insert(args.end(),{"--key",script.id,"--value",script.token});
 }
 if(!serviceJob_.start(systemServiceExecutable_,std::move(args),{},operation=="scripts-run"?330:30,true)){
  handleScriptReply({});
 }
}
void Application::handleScriptReply(pugi::xml_node root){
 const bool okay=serviceJob_.succeeded()&&!*root.attribute("error").value();
 if(serviceOperation_=="scripts-list"){
  if(okay){
   const auto label=scriptListingRoot_<scriptListingRoots_.size()?scriptListingRoots_[scriptListingRoot_].name:std::string{};
   if(!scriptDirectory_.empty())scriptDirectory_+=" | ";scriptDirectory_+=label+": "+root.attribute("directory").as_string();
   for(auto item:root.children("script")){
    if(scriptBundles_.size()>=512)break;
    scriptBundles_.push_back({item.attribute("id").value(),item.attribute("name").value(),item.attribute("version").value(),item.attribute("description").value(),item.attribute("token").value(),scriptRoot_,label});
   }
  }else notify("A script folder is unavailable",true);
  if(++scriptListingRoot_<scriptListingRoots_.size()){
   scriptRoot_=scriptListingRoots_[scriptListingRoot_].path;startScriptRequest("scripts-list");return;
  }
  std::vector<std::string> rows{tr("Remove macOS metadata files")},values{""};
  for(const auto& item:scriptBundles_){rows.push_back(item.name);values.push_back(item.storage.empty()?item.version:item.storage+" · "+item.version);}
  if(access("/usr/lib/retrorun-os/retrorun-sd2",X_OK)==0){rows.push_back(tr("Prepare SD2"));values.push_back("SD2");}
  rows.push_back(tr("Import scripts"));values.push_back("");
  utility_=Utility::Scripts;optionsMenu_.openUtility(tr("SCRIPTS"),std::move(rows));optionsMenu_.setUtilityValues(std::move(values),{});
  if(!scriptReturnId_.empty())for(std::size_t i=0;i<scriptBundles_.size();++i)if(scriptBundles_[i].root.string()+"\n"+scriptBundles_[i].id==scriptReturnId_)scriptMenuSelection_=static_cast<int>(i+1);
  optionsMenu_.setUtilitySelection(scriptMenuSelection_);
 }else if(!okay){
  utility_=Utility::ScriptResult;optionsMenu_.openUtility(tr("SCRIPTS"),{tr(*root.attribute("error").value()?root.attribute("error").value():serviceJob_.error().c_str())},false);return;
 }else{
  utility_=Utility::ScriptResult;std::vector<std::string> rows{tr(root.attribute("exit").as_int()==0?"Script completed":"Script failed")};
  rows.push_back(std::string(tr("Exit code"))+": "+std::to_string(root.attribute("exit").as_int(-1)));
  std::istringstream output(root.child_value("output"));std::string line;bool clipped=false;
  while(rows.size()<260 && std::getline(output,line))if(!line.empty()){
   std::size_t used=0;
   while(used<line.size() && rows.size()<260){
    auto end=std::min(line.size(),used+96);
    while(end>used && end<line.size() && (static_cast<unsigned char>(line[end])&0xc0)==0x80)--end;
    if(end==used)++end;
    rows.push_back(line.substr(used,end-used));used=end;
   }
   if(used<line.size())clipped=true;
  }
  if(root.attribute("truncated").as_bool() || clipped || (rows.size()>=260 && output.peek()!=EOF))rows.push_back(tr("Output was truncated"));
  optionsMenu_.openUtility(tr("SCRIPT RESULT"),std::move(rows));
 }
}
bool Application::handleScriptUtility(OptionsMenu::Request request){
 using Request=OptionsMenu::Request;
 if(utility_==Utility::ScriptBusy || utility_==Utility::ScriptResult || utility_==Utility::ScriptConfirm){
  if(request==Request::UtilityBack){
   const bool listing=utility_==Utility::ScriptBusy && serviceOperation_=="scripts-list";serviceJob_.stop();
   if(listing){utility_=Utility::None;optionsMenu_.close();}else openScripts();return true;
  }
  if(request==Request::ConfirmUtility && utility_==Utility::ScriptConfirm)startScriptRequest("scripts-run");
  return true;
 }
 if(utility_!=Utility::Scripts || request!=Request::UtilitySelect)return false;
 scriptMenuSelection_=optionsMenu_.utilitySelection();
 if(scriptMenuSelection_==0){scriptReturnId_.clear();return false;}
 const auto selected=static_cast<std::size_t>(optionsMenu_.utilitySelection()-1);
 if(selected==scriptBundles_.size()&&access("/usr/lib/retrorun-os/retrorun-sd2",X_OK)==0){startSd2Probe();return true;}
 if(selected>=scriptBundles_.size()){
  scriptReturnId_.clear();
  utility_=Utility::ScriptResult;optionsMenu_.openUtility(tr("IMPORT SCRIPTS"),{tr("Copy each bundle into this folder:"),scriptDirectory_,tr("Required: script.xml, name, version and a POSIX shell entry point.")},false);return true;
 }
 scriptSelected_=selected;scriptReturnId_=scriptBundles_[selected].root.string()+"\n"+scriptBundles_[selected].id;utility_=Utility::ScriptConfirm;const auto& script=scriptBundles_[selected];
 optionsMenu_.openUtilityQuestion(tr("RUN SCRIPT?"),script.name+" · "+script.version+"\n"+script.storage+"\n"+script.description,tr("Run"));return true;
}
