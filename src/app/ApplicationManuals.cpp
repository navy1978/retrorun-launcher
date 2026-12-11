#include "Application.h"
#include "library/RomScanner.h"
#include "i18n/Messages.h"
#include <algorithm>
#include <sstream>
namespace {
const char* languages[]={"","en","it","fr","de","es","pt","ja"};
const char* languageNames[]={"Launcher language","English","Italiano","Français","Deutsch","Español","Português","Japanese"};
const char* languageName(const std::string& code){for(unsigned i=0;i<8;++i)if(code==languages[i])return languageNames[i];return code.empty()?languageNames[0]:"Other";}
}
void Application::openManual(){
 const auto target=contextGame();if(!target.first || !target.second)return;
 manualFromSettings_=false;manualGame_=std::make_pair(*target.first,*target.second);manualPath_.clear();manualPage_=manualPages_=1;manualZoomStep_=0;manualRasterScale_=1;manualZoomPan_={0,0};startManual();
}
void Application::startManual(const std::string& operation){
 if(!manualGame_)return;serviceJob_.stop();serviceOperation_=operation;utility_=Utility::ManualBusy;
 optionsMenu_.openUtility(tr("GAME MANUAL"),{tr(operation=="manual-page"?"Rendering manual page...":"Loading manual..."),tr("B cancels")},false);
 const auto& system=manualGame_->first;const auto& game=manualGame_->second;
 std::vector<std::string> args{"--operation",operation,"--cache",(configDirectory_/"manuals").string(),"--preferences",(configDirectory_/"launcher.xml").string()};
 if(operation=="manual-find")args.insert(args.end(),{"--system",system.name,"--game",game.name,"--path",game.path,"--root",RomScanner::resolveRomPath(system,configDirectory_).string()});
 else args.insert(args.end(),{"--path",manualPath_.string(),"--offset",std::to_string(manualPage_),"--percent","200"});
 if(!serviceJob_.start(systemServiceExecutable_,std::move(args),{},180,true)){utility_=Utility::ManualResult;optionsMenu_.openUtility(tr("GAME MANUAL"),{tr("Manual service unavailable")},false);}
}
void Application::showManualNotice(bool fromSettings){
 manualNoticeView_=fromSettings;utility_=Utility::ManualNotice;
 optionsMenu_.openUtilityQuestion(tr("GAME MANUALS"),tr("Game manuals may be protected by copyright.\n\nRetroRun OS does not include or host copyrighted game manuals. Online manuals may be retrieved from independent third-party services.\n\nPlease ensure that you are authorized to access these materials under the laws applicable to you.\n\nRetroRun OS is not affiliated with or endorsed by the original game publishers."),tr(fromSettings?"Close":"Continue"));
 optionsMenu_.setUtilityFullScreen();
}
void Application::handleManualReply(pugi::xml_node root){
 if(!serviceJob_.succeeded() || *root.attribute("error").value()){
  utility_=Utility::ManualResult;const std::string message=*root.attribute("error").value()?root.attribute("error").value():"Manual request failed";
  optionsMenu_.openUtility(tr("GAME MANUAL"),{tr(message.c_str())},false);return;
 }
 const std::string status=root.attribute("status").value();
 if(serviceOperation_=="manual-status" || status=="account"){
  manualAccountKnown_=true;manualAccountConfigured_=root.attribute("account").as_bool();
  const int selected=optionsMenu_.utilitySelection();openManualSettings();optionsMenu_.setUtilitySelection(std::clamp(selected,0,5));return;
 }
 if(status=="ready"){manualPath_=root.attribute("path").value();manualPage_=1;startManual("manual-page");return;}
 if(status=="notice"){showManualNotice(false);return;}
 if(status=="page"){
  manualPage_=std::max(1u,root.attribute("page").as_uint(1));manualPages_=std::max(1u,root.attribute("pages").as_uint(1));utility_=Utility::ManualDocument;
  optionsMenu_.openUtility(std::string(tr("MANUAL"))+"  "+std::to_string(manualPage_)+" / "+std::to_string(manualPages_)+" · L1/R1",{},false);
  manualRasterScale_=root.attribute("scale").as_uint(1);
  optionsMenu_.setUtilityFullScreen();optionsMenu_.setUtilityImage(root.attribute("image").value());
  applyManualZoom();optionsMenu_.setUtilityImagePan(manualZoomPan_);manualZoomPan_={0,0};return;
 }
 utility_=Utility::ManualResult;const char* message=status=="unconfigured"?"Online manual downloads require ScreenScraper developer credentials in this build. Local PDFs are supported.":status=="disabled"?"Online manuals are disabled. No local manual was found.":"No manual found.";
 optionsMenu_.openUtilityText(tr("GAME MANUAL"),tr(message));
}
void Application::openManualSettings(){
 manualFromSettings_=true;utility_=Utility::ManualSettings;optionsMenu_.openUtility(tr("Manuals & ScreenScraper"),{tr("Online manuals"),tr("Preferred language"),tr("Fallback language"),tr("Legal notice"),tr("ScreenScraper account (optional)"),tr("Remove optional account")});
 optionsMenu_.setUtilityValues({tr(settings_.manualsOnline?"ON":"OFF"),tr(languageName(settings_.manualsPreferredLanguage)),tr(languageName(settings_.manualsFallbackLanguage)),tr("View"),tr(manualAccountConfigured_?"Configured":"Not configured"),""},{settings_.manualsOnline,false,false,false,manualAccountConfigured_,false});
 if(!manualAccountKnown_){serviceJob_.stop();serviceOperation_="manual-status";serviceJob_.start(systemServiceExecutable_,{"--operation","manual-status","--preferences",(configDirectory_/"launcher.xml").string()});}
}
bool Application::handleManualUtility(OptionsMenu::Request request){
 using Request=OptionsMenu::Request;
 if(utility_==Utility::ManualExit){
  if(request==Request::ConfirmUtility){utility_=Utility::None;optionsMenu_.close();openContextMenu();}
  else if(optionsMenu_.page()==OptionsMenu::Page::Utility)utility_=Utility::ManualDocument;
  return true;
 }
 if(utility_!=Utility::ManualSettings && utility_!=Utility::ManualLanguage && utility_!=Utility::ManualNotice && utility_!=Utility::ManualBusy && utility_!=Utility::ManualResult && utility_!=Utility::ManualDocument)return false;
 if(request==Request::UtilityBack){
  serviceJob_.stop();
  if(utility_==Utility::ManualSettings){utility_=Utility::None;optionsMenu_.openSettings(settings_.language,11);}
  else if(utility_==Utility::ManualLanguage || (utility_==Utility::ManualNotice && manualNoticeView_))openManualSettings();
  else if(manualFromSettings_)openManualSettings();
  else{utility_=Utility::None;optionsMenu_.close();openContextMenu();}return true;
 }
 if(request==Request::ConfirmUtility && utility_==Utility::ManualNotice){
  if(manualNoticeView_){openManualSettings();return true;}
  try{auto candidate=settings_;candidate.manualsLegalNoticeVersion=1;candidate.save(configDirectory_/"launcher.xml");settings_=std::move(candidate);startManual();}
  catch(...){notify("Cannot save manual preferences",true);}return true;
 }
 if(request!=Request::UtilitySelect)return true;
 const auto selected=optionsMenu_.utilitySelection();
 if(utility_==Utility::ManualSettings){
  if(selected==3){showManualNotice(true);return true;}
  if(selected==4){textPurpose_=TextPurpose::ManualUsername;textEntry_.open(tr("OPTIONAL SCREENSCRAPER USERNAME"));return true;}
  if(selected==5){saveManualAccount({},true);return true;}
  if(selected==1 || selected==2){manualFallback_=selected==2;utility_=Utility::ManualLanguage;std::vector<std::string> rows;for(auto name:languageNames)rows.push_back(tr(name));optionsMenu_.openUtility(tr("MANUAL LANGUAGE"),std::move(rows));const auto& value=manualFallback_?settings_.manualsFallbackLanguage:settings_.manualsPreferredLanguage;for(int i=0;i<8;++i)if(value==languages[i]){optionsMenu_.setUtilityActive(i);optionsMenu_.setUtilitySelection(i);}return true;}
 }
 try{
  auto candidate=settings_;
  if(utility_==Utility::ManualSettings && selected==0)candidate.manualsOnline=!candidate.manualsOnline;
  else if(utility_==Utility::ManualLanguage && selected>=0 && selected<8)(manualFallback_?candidate.manualsFallbackLanguage:candidate.manualsPreferredLanguage)=languages[selected];
  else return true;
  candidate.save(configDirectory_/"launcher.xml");settings_=std::move(candidate);openManualSettings();
 }catch(...){notify("Cannot save manual preferences",true);}return true;
}
bool Application::handleManualKey(SDL_Keycode key){
 if(utility_!=Utility::ManualDocument)return false;
 if(key==SDLK_f || key==SDLK_x){changeManualZoom(-1);return true;}
 if(key!=SDLK_PAGEUP && key!=SDLK_PAGEDOWN)return false;
 const int next=std::clamp(int(manualPage_)+(key==SDLK_PAGEUP?-1:1),1,int(manualPages_));
 if(next!=int(manualPage_)){manualPage_=next;manualZoomPan_={0,0};startManual("manual-page");}
 return true; // Zoom/pan/back share the image action path for keys and controller.
}

void Application::saveManualAccount(const std::string& secret,bool remove){
 serviceJob_.stop();serviceOperation_="manual-account";utility_=Utility::ManualBusy;
 optionsMenu_.openUtility(tr("MANUALS"),{tr("Saving optional account...")},false);
 if(!serviceJob_.start(systemServiceExecutable_,{"--operation","manual-account","--preferences",(configDirectory_/"launcher.xml").string(),"--enabled",remove?"false":"true"},secret)){
  utility_=Utility::ManualResult;optionsMenu_.openUtility(tr("MANUALS"),{tr("Cannot store optional ScreenScraper account")},false);
 }
}
bool Application::handleManualText(const std::string& value){
 if(textPurpose_==TextPurpose::ManualUsername){
  if(value.empty()){textEntry_.close();return true;}
  manualUsername_=value;textPurpose_=TextPurpose::ManualPassword;textEntry_.open(tr("OPTIONAL SCREENSCRAPER PASSWORD"),{},true,256);return true;
 }
 if(textPurpose_!=TextPurpose::ManualPassword)return false;
 pugi::xml_document xml;auto node=xml.append_child("account");node.append_attribute("username")=manualUsername_.c_str();node.append_attribute("password")=value.c_str();std::ostringstream output;xml.save(output,"",pugi::format_raw);auto secret=output.str();saveManualAccount(secret);std::fill(secret.begin(),secret.end(),'\0');return true;
}

void Application::applyManualZoom(){
 const unsigned level=manualZoomStep_;
 optionsMenu_.setUtilityImageZoom(level?float(level)/manualRasterScale_:1.f,level==0);
 optionsMenu_.setUtilityTitle(std::string(tr("MANUAL"))+"  "+std::to_string(manualPage_)+" / "+std::to_string(manualPages_)+" · "+(level==0?tr("Fit"):level==1?"1x":"2x"));
}
void Application::changeManualZoom(int direction){
 const auto next=std::clamp(int(manualZoomStep_)+direction,0,2);if(next==int(manualZoomStep_))return;
 manualZoomStep_=unsigned(next);applyManualZoom();
}
