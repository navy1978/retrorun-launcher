#include "Application.h"
#include "ui/FileSize.h"
#include "i18n/Messages.h"
#include <algorithm>
#include <iostream>

void Application::openEmulatorTests(){utility_=Utility::EmulatorTests;testBatch_=false;startEmulatorTests("tests-list");}
void Application::showEmulatorTests(){
 utility_=Utility::EmulatorTests;redraw_=true;
 if(testPage_==TestPage::Result){optionsMenu_.openUtilityText(tr("EMULATOR TEST RESULTS"),testMessage_);return;}
 if(testPage_==TestPage::Details){
  optionsMenu_.openUtility(emulatorTest_.name,{tr("License"),tr("Purpose"),tr("Status"),tr("Download & Test"),tr("Test Again"),tr("Delete Test ROM"),tr("Test Details")});
  optionsMenu_.setUtilityValues({emulatorTest_.license,emulatorTest_.description,tr(emulatorTest_.status.c_str())},{false,false,emulatorTest_.status=="TEST PASSED"});return;
 }
 std::vector<std::string> rows{tr("Run All Available Tests")},values{tr("Launch tests only")};std::vector<bool> active{false};
 for(const auto& sys:emulatorTestSystems_){rows.push_back(sys.second);auto it=std::find_if(emulatorTests_.begin(),emulatorTests_.end(),[&](const auto& e){return e.system==sys.first && e.reason.empty();});if(it==emulatorTests_.end())it=std::find_if(emulatorTests_.begin(),emulatorTests_.end(),[&](const auto& e){return e.system==sys.first;});values.push_back(it==emulatorTests_.end()?tr("UNAVAILABLE"):tr(it->status.c_str()));active.push_back(it!=emulatorTests_.end() && it->status=="TEST PASSED");}
 optionsMenu_.openUtility(tr("EMULATOR TEST SUITE"),std::move(rows));optionsMenu_.setUtilityValues(std::move(values),std::move(active));
}
void Application::startEmulatorTests(const std::string& operation){
 serviceJob_.stop();utility_=Utility::EmulatorTests;serviceOperation_=operation;testPage_=TestPage::Busy;testProgress_=UINT64_MAX;testEvent_=0;testPhase_.clear();
 optionsMenu_.openUtility(tr("EMULATOR TEST SUITE"),{tr(operation=="tests-download"?"Downloading and verifying test ROM...":"Please wait..."),tr("B: Cancel")},false);redraw_=true;prepareStorageRoots();
 if(storageRoots_.empty()){testMessage_=tr("Game storage unavailable");testPage_=TestPage::Result;showEmulatorTests();return;}
 std::vector<std::string> args{"--operation",operation,"--root",storageRoots_.front().path.string(),"--preferences",configDirectory_.string(),"--systems",systemsConfigPath_.string(),"--core",coreServiceExecutable_.string(),"--key",emulatorTest_.id};
 if(operation=="tests-failed")args.insert(args.end(),{"--value",testMessage_.substr(0,900)});
 // Development builds use the same catalog as the installed OS service.
 for(const auto& p:{systemServiceExecutable_.parent_path()/"resources/testsuite/test-roms.json",systemServiceExecutable_.parent_path()/"../source/resources/testsuite/test-roms.json",std::filesystem::path("/usr/share/retrorun/test-roms.json")})if(std::filesystem::is_regular_file(p)){args.insert(args.end(),{"--manifest",p.string()});break;}
 if(!serviceJob_.start(systemServiceExecutable_,std::move(args),{},1800,true,true)){testMessage_=serviceJob_.error();testPage_=TestPage::Result;showEmulatorTests();}
}
void Application::handleEmulatorTestsReply(pugi::xml_node root){
 if(!serviceJob_.succeeded() || *root.attribute("error").value()){
  testMessage_=*root.attribute("error").value()?root.attribute("error").value():serviceJob_.error();
  if(serviceOperation_=="tests-download" || serviceOperation_=="tests-prepare"){startEmulatorTests("tests-failed");return;}
  testPage_=TestPage::Result;showEmulatorTests();return;
 }
 auto parse=[](pugi::xml_node n){EmulatorTestItem e;e.id=n.attribute("id").value();e.system=n.attribute("system").value();e.name=n.attribute("name").value();e.description=n.attribute("description").value();e.license=n.attribute("license").value();e.source=n.attribute("source").value();e.bios=n.attribute("bios").value();e.reason=n.attribute("reason").value();e.status=n.attribute("status").value();e.core=n.attribute("core").value();e.seconds=n.attribute("seconds").value();e.exit=n.attribute("exit").value();e.signal=n.attribute("signal").value();e.diagnostic=n.attribute("diagnostic").value();return e;};
 if(serviceOperation_=="tests-list"){
  emulatorTests_.clear();emulatorTestSystems_.clear();for(auto n:root.children("test"))emulatorTests_.push_back(parse(n));for(auto n:root.children("system"))emulatorTestSystems_.emplace_back(n.attribute("id").value(),n.attribute("name").value());
  if(std::any_of(emulatorTests_.begin(),emulatorTests_.end(),[](const auto& e){return e.system=="doom";}) && std::none_of(emulatorTestSystems_.begin(),emulatorTestSystems_.end(),[](const auto& s){return s.first=="doom";}))emulatorTestSystems_.emplace_back("doom","DOOM / Freedoom");
  testNotice_=root.attribute("notice").value();testPage_=TestPage::List;showEmulatorTests();return;
 }
 if(serviceOperation_=="tests-batch"){testBatch_=true;startEmulatorTests("tests-next");return;}
 if(serviceOperation_=="tests-failed"){if(testBatch_)startEmulatorTests("tests-next");else{testPage_=TestPage::Result;showEmulatorTests();}return;}
 if(serviceOperation_=="tests-next"){
  if(*root.attribute("next").value()){emulatorTest_.id=root.attribute("next").value();startEmulatorTests("tests-prepare");return;}
  testBatch_=false;testMessage_=tr("Launch tests only; emulation accuracy was not assessed.");unsigned passed=0,failed=0;for(auto n:root.children("test")){auto e=parse(n);if(e.status=="TEST PASSED")++passed;else ++failed;testMessage_+="\n"+std::string(n.attribute("systemName").value())+": "+tr(e.status.c_str());}testMessage_+="\n\n"+std::to_string(passed)+" "+tr("passed")+", "+std::to_string(failed)+" "+tr("failed")+"\n"+tr("Total time")+": "+std::to_string(root.attribute("seconds").as_ullong())+"s";testPage_=TestPage::Result;showEmulatorTests();return;
 }
 if(serviceOperation_=="tests-download"){startEmulatorTests("tests-prepare");return;}
 if(serviceOperation_=="tests-delete" || serviceOperation_=="tests-cancel"){testBatch_=false;startEmulatorTests("tests-list");return;}
 if(serviceOperation_=="tests-resume"){
  testBatch_=root.attribute("batch").as_bool();if(testBatch_){startEmulatorTests("tests-next");return;}if(auto n=root.child("test")){emulatorTest_=parse(n);testPage_=TestPage::Details;showEmulatorTests();}else startEmulatorTests("tests-list");return;
 }
 if(serviceOperation_=="tests-prepare"){
  try{
   if(!session_)throw std::runtime_error("Session supervisor unavailable");
   auto launch=root.child("launch");LaunchRequest request;request.workingDirectory=launch.attribute("directory").value();request.corePath=launch.attribute("core").value();for(auto a:launch.children("arg"))request.arguments.push_back(a.text().as_string());
   // The normal session supervisor releases the GUI, runs the normal prepared
   // core argv and restarts the GUI. Tests never enter the user's game library
   // or Last Played and never introduce an alternative emulator process runner.
   pendingSession_=session_->prepare(request,launch.attribute("system").value(),launch.attribute("rom").value(),"tests");pendingSession_.insert(pendingSession_.begin()+1,{"--test-result",launch.attribute("receipt").value()});
   backgroundMusic_.stop();musicRequested_=MusicMode::Off;if(scrapeJob_.running())scrapeJob_.stop();SDL_SetRenderDrawColor(renderer_,0,0,0,255);SDL_RenderClear(renderer_);SDL_RenderPresent(renderer_);running_=false;
  }catch(const std::exception& e){testMessage_=e.what();testPage_=TestPage::Result;showEmulatorTests();}return;
 }
}
bool Application::handleEmulatorTestsUtility(OptionsMenu::Request request){
 if(utility_!=Utility::EmulatorTests)return false;
 using R=OptionsMenu::Request;
 if(request==R::UtilityBack){if(testPage_==TestPage::List){optionsMenu_.close();utility_=Utility::None;}else if(testPage_==TestPage::Busy){serviceJob_.stop();startEmulatorTests("tests-cancel");}else startEmulatorTests("tests-list");return true;}
 if(request==R::ConfirmUtility && testPage_==TestPage::Confirm){startEmulatorTests(testPending_);return true;}
 if(request!=R::UtilitySelect)return true;
 const auto index=optionsMenu_.utilitySelection();
 if(testPage_==TestPage::List){
  if(index==0){testPending_="tests-batch";testPage_=TestPage::Confirm;optionsMenu_.openUtilityQuestion(tr("RUN ALL AVAILABLE TESTS"),testNotice_+"\n\n"+tr("Each test opens an emulator. Inspect video, audio and controls, wait at least 5 seconds, then exit normally. The next test starts after returning."),tr("Continue"),8);return true;}
  if(index<1 || static_cast<std::size_t>(index)>emulatorTestSystems_.size())return true;
  const auto& system=emulatorTestSystems_[index-1];auto it=std::find_if(emulatorTests_.begin(),emulatorTests_.end(),[&](const auto& e){return e.system==system.first && e.reason.empty();});if(it==emulatorTests_.end())it=std::find_if(emulatorTests_.begin(),emulatorTests_.end(),[&](const auto& e){return e.system==system.first;});
  if(it==emulatorTests_.end()){testMessage_=tr("No verified redistributable test is available for this system.");testPage_=TestPage::Result;}else{emulatorTest_=*it;testPage_=TestPage::Details;}showEmulatorTests();return true;
 }
 if(testPage_==TestPage::Details && index==6){
  testMessage_=emulatorTest_.name+"\n\n"+tr("Core")+": "+emulatorTest_.core+"\n"+tr("Runtime / exit")+": "+(emulatorTest_.seconds.empty()?"—":emulatorTest_.seconds+"s / "+emulatorTest_.exit)+"\n"+emulatorTest_.diagnostic+"\n"+emulatorTest_.reason+"\n"+emulatorTest_.bios+"\n\n"+emulatorTest_.description+"\n\n"+emulatorTest_.source;
  testPage_=TestPage::Result;showEmulatorTests();return true;
 }
 if(testPage_==TestPage::Details && index>=3 && index<=5){
  if(index!=5 && !emulatorTest_.reason.empty()){notify(emulatorTest_.reason,true);return true;}
  testPending_=index==3?"tests-download":index==4?"tests-prepare":"tests-delete";testPage_=TestPage::Confirm;
  optionsMenu_.openUtilityQuestion(emulatorTest_.name,index==5?tr("Delete this downloaded test ROM?"):testNotice_+"\n\n"+tr("Inspect the test, wait at least 5 seconds, then exit normally. A successful launch does not prove emulation accuracy."),tr("Continue"),8);
 }return true;
}
void Application::updateEmulatorTestsProgress(){
 if(utility_!=Utility::EmulatorTests || testPage_!=TestPage::Busy || (serviceOperation_!="tests-download" && serviceOperation_!="tests-batch") || !serviceJob_.running())return;
 const auto bytes=serviceJob_.transferred();if(testProgress_==bytes && testEvent_==serviceJob_.eventRevision())return;testProgress_=bytes;
 if(testEvent_!=serviceJob_.eventRevision()){testEvent_=serviceJob_.eventRevision();pugi::xml_document event;if(event.load_string(serviceJob_.event().c_str()))testPhase_=tr(event.child("event").attribute("label").value());}
 const auto total=serviceJob_.transferTotal();optionsMenu_.openUtility(tr("DOWNLOADING TEST ROM"),{testPhase_.empty()?emulatorTest_.name:testPhase_,total?std::to_string(bytes*100/total)+"%":tr("Downloading..."),formatFileSize(bytes)+(total?" / "+formatFileSize(total):""),tr("B: Cancel")},false);optionsMenu_.setUtilityProgress(total?static_cast<double>(bytes)/total:-1);redraw_=true;
}
