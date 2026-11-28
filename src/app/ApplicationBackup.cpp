#include <charconv>
#include "Application.h"
#include "i18n/Messages.h"
#include "model/BackupOptions.h"
#include <algorithm>
#include <ctime>
#include <iomanip>
#include <sstream>

namespace {
std::string backupSize(std::uint64_t bytes){std::ostringstream s;if(bytes<1024)s<<bytes<<" B";else if(bytes<1048576)s<<bytes/1024<<" KiB";else s<<std::fixed<<std::setprecision(1)<<double(bytes)/1048576<<" MiB";return s.str();}
std::string backupDate(std::uint64_t created){const auto time=static_cast<std::time_t>(created);std::tm tm{};char text[64];if(!localtime_r(&time,&tm) || !std::strftime(text,sizeof(text),"%d %b %Y · %H:%M",&tm))return tr("Unknown date");return text;}
bool containsCategory(const std::string& list,const std::string& id){return (","+list+",").find(","+id+",")!=std::string::npos;}
}
void Application::openBackup(){serviceJob_.stop();backupPage_=BackupPage::Home;backupPassword_.clear();if(backupCategories_.empty())for(const auto& c:backupCategories)backupCategories_.push_back({c.id,c.label,true,c.selected});showBackup();}
void Application::showBackup(){
    utility_=Utility::BackupMenu;std::vector<std::string> rows,values;std::vector<bool> active;std::string title=tr("BACKUP & RESTORE");
    auto value=[&](const std::string& label,const std::string& state,bool on=false){rows.push_back(label);values.push_back(state);active.push_back(on);};
    switch(backupPage_){
    case BackupPage::Home:rows={tr("Create Backup"),tr("Restore Backup"),tr("Manage Backups"),tr("Cloud Accounts")};break;
    case BackupPage::Create:case BackupPage::RestoreContents:
        title=tr(backupPage_==BackupPage::Create?"CREATE BACKUP":"RESTORE CONTENTS");
        for(const auto& c:backupCategories_)value(tr(c.label.c_str()),tr(!c.available?"Unavailable":c.selected?"ON":"OFF"),c.available && c.selected);
        if(backupPage_==BackupPage::Create){std::string destination=tr("Local");for(const auto& a:backupAccounts_)if(a.id==backupDestination_)destination=a.name;value(tr("Destination"),destination);rows.push_back(tr("Add Cloud Account"));rows.push_back(tr("Create Backup"));}
        else rows.push_back(tr("Restore"));break;
    case BackupPage::Restore:title=tr("RESTORE BACKUP");rows={tr("Local Backups"),tr("Cloud Backups")};break;
    case BackupPage::Destination:
        title=tr("BACKUP DESTINATION");if(!backupUpload_ && backupListMode_!="cloud")rows.push_back(tr("Local"));for(const auto& a:backupAccounts_)rows.push_back(a.name);if(backupAccounts_.empty())rows.push_back(tr("Add Cloud Account"));break;
    case BackupPage::Accounts:
        title=tr("CLOUD ACCOUNTS");rows.push_back(tr("Add Account"));for(const auto& a:backupAccounts_)value(a.name,tr(a.connected?"Connected":"Configured"),a.connected);
        // Keep right-hand values aligned with the leading Add Account row.
        values.insert(values.begin(),"");active.insert(active.begin(),false);break;
    case BackupPage::List:
        title=tr(backupListMode_=="manage"?"MANAGE BACKUPS":"RESTORE BACKUP");
        for(const auto& b:backupItems_)value(backupDate(b.created)+" · "+b.device,b.readable?backupSize(b.bytes)+" · "+tr(b.location.c_str()):tr("Unavailable"));
        if(backupListMode_=="manage" && backupListAccount_.empty())rows.push_back(tr("Cloud Backups"));
        if(rows.empty())rows.push_back(tr("No backups found"));break;
    case BackupPage::Details:
        title=tr("BACKUP DETAILS");value(tr("Created"),backupDate(backupItem_.created));value(tr("Device"),backupItem_.device);value(tr("Size"),backupSize(backupItem_.bytes));
        if(backupItem_.managed){std::string contents;for(const auto& c:backupCategories_)if(containsCategory(backupItem_.categories,c.id)){if(!contents.empty())contents+=" + ";contents+=tr(c.label.c_str());}value(tr("Contents"),contents);}
        else value(tr("Contents"),tr("Older backup: recover files separately"));
        rows.insert(rows.end(),{tr("Restore"),tr("Upload to Cloud"),tr("Delete"),tr("Verify Backup")});break;
    case BackupPage::Providers:title=tr("ADD CLOUD ACCOUNT");for(const auto& p:backupProviders_)rows.push_back(p.name);break;
    case BackupPage::Account:
        title=backupAccount_.name;rows={tr("Test Connection"),tr("Rename"),tr("Reconnect"),tr("Disconnect")};break;
    case BackupPage::AccountForm:
        title=tr("CONNECT ACCOUNT");value(tr("Name"),backupFriendly_);value(tr(backupProvider_.id=="sftp"?"Host":"HTTPS server"),backupAddress_);
        value(tr("Port"),backupProvider_.id=="sftp"?backupPort_:"—");value(tr("Username"),backupUser_);value(tr("Password"),backupPassword_.empty()?tr("Not set"):"********");rows.push_back(tr("Connect"));break;
    case BackupPage::Message:if(backupRecoveryPending_)optionsMenu_.openUtility(title,{backupMessage_,tr("Retry Recovery")});else if(backupConfigure_){optionsMenu_.openUtility(title,{backupMessage_,tr("Configure Account")});optionsMenu_.setUtilitySelection(1);}else optionsMenu_.openUtilityText(title,backupMessage_);return;
    default:return;
    }
    optionsMenu_.openUtility(title,std::move(rows));if(!values.empty())optionsMenu_.setUtilityValues(std::move(values),std::move(active));redraw_=true;
}
void Application::backupQuestion(const std::string& operation,const std::string& title,const std::string& body){
    backupPending_=operation;backupReturn_=backupPage_;backupPage_=BackupPage::Confirm;utility_=Utility::BackupConfirm;optionsMenu_.openUtilityQuestion(title,body,tr("Continue"),5);
}
void Application::startBackup(const std::string& operation,const std::string& secret){
    serviceJob_.stop();backupConfigure_=false;serviceOperation_=operation;backupReturn_=backupPage_==BackupPage::Confirm?backupReturn_:backupPage_;backupPage_=BackupPage::Busy;utility_=Utility::BackupBusy;
    backupProgress_=UINT64_MAX;backupEvent_=0;backupCommit_=operation=="backup-recover";backupPhase_=tr(backupCommit_?"Recovering the interrupted restore...":"Please wait...");
    optionsMenu_.openUtility(tr("BACKUP & RESTORE"),{backupPhase_,tr(backupCommit_?"Finishing restore. Please wait...":"B: Cancel")},false);
    prepareStorageRoots();if(storageRoots_.empty() && operation.rfind("backup-",0)==0){backupMessage_=tr("Game storage unavailable");backupPage_=BackupPage::Message;showBackup();return;}
    std::vector<std::string> args{"--operation",operation,"--root",storageRoots_.empty()?std::string{}:storageRoots_.front().path.string(),"--preferences",configDirectory_.string(),"--config",(configDirectory_.parent_path()/"rclone/rclone.conf").string()};
    if(operation.rfind("cloud-",0)==0){args.insert(args.end(),{"--key",backupAccount_.id});if(operation=="cloud-rename")args.insert(args.end(),{"--value",backupFriendly_});}
    else if(operation=="backup-list-cloud")args.insert(args.end(),{"--service",backupListAccount_});
    else if(operation!="backup-status" && operation!="backup-list"){
        args.insert(args.end(),{"--key",backupItem_.id,"--service",operation=="backup-send" || operation=="backup-create"?backupDestination_:backupItem_.account,"--overwrite","true"});
        if(backupItem_.cloud && operation!="backup-create")args.insert(args.end(),{"--value","cloud"});
        std::string selected;for(const auto& c:backupCategories_)if(c.available && c.selected){if(!selected.empty())selected+=',';selected+=c.id;}
        if(operation=="backup-create")args.insert(args.end(),{"--value",selected});
        if(operation=="backup-apply")args.insert(args.end(),{"--path",selected});
    }
    if(operation=="cloud-disconnect")args.insert(args.end(),{"--overwrite","true"});
    const bool interactive=operation=="cloud-add" || operation=="cloud-reconnect";
    if(!serviceJob_.start(systemServiceExecutable_,std::move(args),secret,3600,true,true,interactive)){backupMessage_=tr(serviceJob_.error().c_str());backupPage_=BackupPage::Message;showBackup();}
    else if(operation=="backup-apply")backupRecoveryPending_=true;
}
void Application::handleBackupReply(pugi::xml_node root){
    backupCommit_=false;
    if(!serviceJob_.succeeded() || *root.attribute("error").value()){
        backupMessage_=tr(*root.attribute("error").value()?root.attribute("error").value():serviceJob_.error().c_str());
        if(serviceOperation_=="backup-apply"){backupRecoveryError_=backupMessage_;startBackup("backup-recover");backupCommit_=true;return;}
        if(serviceOperation_=="backup-create")backupMessage_+="\n\n"+std::string(tr("If cloud upload failed, check Local Backups for the safety copy."));
        const std::string code=root.attribute("code").value();backupConfigure_=code=="authentication" || code=="configuration";
        backupPage_=BackupPage::Message;showBackup();return;
    }
    if(serviceOperation_=="backup-apply" || serviceOperation_=="backup-recover")backupRecoveryPending_=false;
    if(serviceOperation_=="backup-status"){
        backupCategories_.clear();for(auto c:root.children("category"))backupCategories_.push_back({c.attribute("id").value(),c.attribute("label").value(),c.attribute("available").as_bool(),c.attribute("selected").as_bool()});
        backupAccounts_.clear();for(auto a:root.children("account"))backupAccounts_.push_back({a.attribute("id").value(),a.attribute("name").value(),{},false});
        backupDestination_.clear();backupListMode_.clear();backupItem_={};backupPage_=BackupPage::Create;showBackup();return;
    }
    if(serviceOperation_=="cloud-accounts"){
        backupAccounts_.clear();backupProviders_.clear();for(auto a:root.children("account"))backupAccounts_.push_back({a.attribute("id").value(),a.attribute("name").value(),a.attribute("provider").value(),a.attribute("connected").as_bool()});
        for(auto p:root.children("provider"))backupProviders_.push_back({p.attribute("id").value(),p.attribute("name").value(),p.attribute("browser").as_bool()});
        backupPage_=backupReturn_==BackupPage::Destination?BackupPage::Destination:BackupPage::Accounts;showBackup();return;
    }
    if(serviceOperation_=="backup-list" || serviceOperation_=="backup-list-cloud"){
        backupItems_.clear();for(auto b:root.children("backup"))backupItems_.push_back({b.attribute("id").value(),b.attribute("device").value(),b.attribute("categories").value(),b.attribute("location").value(),b.attribute("account").value(),b.attribute("created").as_ullong(),b.attribute("bytes").as_ullong(),b.attribute("count").as_uint(),b.attribute("managed").as_bool(),b.attribute("readable").as_bool(),b.attribute("cloud").as_bool()});
        backupPage_=BackupPage::List;showBackup();return;
    }
    if(serviceOperation_=="cloud-rename" || serviceOperation_=="cloud-disconnect" || serviceOperation_=="cloud-add" || serviceOperation_=="cloud-reconnect"){backupPassword_.clear();backupPage_=BackupPage::Accounts;startBackup("cloud-accounts");return;}
    backupMessage_=tr(serviceOperation_=="backup-recover"?"Restore recovery completed":serviceOperation_=="backup-create"?"Backup created":serviceOperation_=="backup-send"?"Backup uploaded":serviceOperation_=="backup-remove"?"Backup deleted":serviceOperation_=="cloud-test"?"Connection successful":"Restore completed");
    if(serviceOperation_=="backup-recover" && !backupRecoveryError_.empty()){backupMessage_=backupRecoveryError_;backupRecoveryError_.clear();}
    if(serviceOperation_=="backup-check"){
        backupMessage_=tr(root.attribute("valid").as_bool()?"Backup is valid":"Backup damaged");
        backupMessage_+="\n"+std::to_string(root.attribute("verified").as_uint())+" "+tr("files verified");
        if(!root.attribute("valid").as_bool())backupMessage_+="\n"+std::to_string(root.attribute("missing").as_uint())+" "+tr("files missing")+"\n"+std::to_string(root.attribute("mismatched").as_uint())+" "+tr("checksum mismatches");
    }
    if(serviceOperation_=="backup-apply"){
        searchDirty_=activityDirty_=true;
        if(root.attribute("restart").as_bool())backupMessage_+="\n\n"+std::string(tr("Restart the launcher to load restored settings."));
        if(root.attribute("legacy").as_bool())backupMessage_+="\n\n"+std::string(tr("Files recovered into the Restored folder on game storage."));
    }
    backupPage_=BackupPage::Message;showBackup();
}
bool Application::handleBackupUtility(OptionsMenu::Request request){
    using R=OptionsMenu::Request;if(utility_!=Utility::BackupMenu && utility_!=Utility::BackupBusy && utility_!=Utility::BackupConfirm && utility_!=Utility::BackupResult)return false;
    if(backupConfigure_ && !backupRecoveryPending_ && backupPage_==BackupPage::Message && request==R::UtilitySelect){startBackup("cloud-accounts");return true;}
    if(backupRecoveryPending_ && backupPage_==BackupPage::Message){if(request==R::UtilitySelect){startBackup("backup-recover");backupCommit_=true;}return true;}
    if(request==R::UtilityBack){
        if(backupCommit_)return true;
        if(backupPage_==BackupPage::Home){utility_=Utility::None;optionsMenu_.close();return true;}
        if(serviceJob_.running()){const bool restoring=serviceOperation_=="backup-apply";serviceJob_.stop();if(restoring){backupRecoveryError_=tr("Restore stopped. Recovery check completed.");startBackup("backup-recover");backupCommit_=true;return true;}}backupPassword_.clear();
        if(backupPage_==BackupPage::Details || backupPage_==BackupPage::RestoreContents){backupPage_=BackupPage::List;showBackup();}
        else if(backupPage_==BackupPage::Account || backupPage_==BackupPage::Providers || backupPage_==BackupPage::AccountForm){backupPage_=BackupPage::Accounts;startBackup("cloud-accounts");}
        else if(backupPage_==BackupPage::Confirm){backupPage_=backupReturn_;showBackup();}
        else{backupPage_=BackupPage::Home;showBackup();}return true;
    }
    if(backupPage_==BackupPage::Trust && request==R::ConfirmUtility){serviceJob_.send("<answer value=\"true\"/>");backupPage_=BackupPage::Busy;utility_=Utility::BackupBusy;optionsMenu_.openUtility(tr("CONNECT ACCOUNT"),{tr("Connecting..."),tr("B: Cancel")},false);return true;}
    if(backupPage_==BackupPage::Confirm && request==R::ConfirmUtility){startBackup(backupPending_);return true;}
    if(request!=R::UtilitySelect)return true;const auto index=std::size_t(optionsMenu_.utilitySelection());
    if(backupPage_==BackupPage::Choice){if(index<backupChoices_.size()){pugi::xml_document d;d.append_child("answer").append_attribute("value")=backupChoices_[index].c_str();std::ostringstream s;d.save(s,"",pugi::format_raw);serviceJob_.send(s.str());backupPage_=BackupPage::Busy;optionsMenu_.openUtility(tr("CONNECT ACCOUNT"),{tr("Connecting..."),tr("B: Cancel")},false);}return true;}
    if(serviceJob_.running())return true;
    switch(backupPage_){
    case BackupPage::Home:
        if(index==0)startBackup("backup-status");else if(index==1){backupPage_=BackupPage::Restore;showBackup();}else if(index==2){backupListMode_="manage";backupListAccount_.clear();startBackup("backup-list");}else startBackup("cloud-accounts");break;
    case BackupPage::Create:case BackupPage::RestoreContents:
        if(index<backupCategories_.size()){auto& c=backupCategories_[index];if(c.available)c.selected=!c.selected;showBackup();optionsMenu_.setUtilitySelection(int(index));}
        else if(backupPage_==BackupPage::RestoreContents){if(std::any_of(backupCategories_.begin(),backupCategories_.end(),[](const auto& c){return c.available && c.selected;}))backupQuestion("backup-apply",tr("RESTORE BACKUP?"),tr("Replace the selected saves and settings after verification? Other files are kept."));else notify("Select at least one category",true);}
        else if(index==backupCategories_.size()){backupUpload_=false;backupPage_=BackupPage::Destination;showBackup();}
        else if(index==backupCategories_.size()+1){backupPage_=BackupPage::Accounts;startBackup("cloud-accounts");}
        else if(std::none_of(backupCategories_.begin(),backupCategories_.end(),[](const auto& c){return c.available && c.selected;})){backupMessage_=tr("Select at least one category");backupPage_=BackupPage::Message;showBackup();}
        else backupQuestion("backup-create",tr("CREATE BACKUP?"),tr("Create a backup of the selected data? A local safety copy is kept for cloud backups."));break;
    case BackupPage::Restore:
        backupListMode_="restore";backupListAccount_.clear();if(index==0)startBackup("backup-list");else{backupUpload_=false;backupListMode_="cloud";backupPage_=BackupPage::Destination;startBackup("cloud-accounts");}break;
    case BackupPage::List:
        if(index<backupItems_.size()){backupItem_=backupItems_[index];backupPage_=BackupPage::Details;showBackup();}
        else if(backupListMode_=="manage"){backupListMode_="cloud";backupUpload_=false;backupPage_=BackupPage::Destination;startBackup("cloud-accounts");}break;
    case BackupPage::Details:
        if(index<4)break;
        if(index==6){backupQuestion("backup-remove",tr("DELETE BACKUP?"),tr("Permanently delete this backup? Your current saves are kept."));break;}
        if(!backupItem_.readable){backupMessage_=tr("This backup is damaged or unavailable.");backupPage_=BackupPage::Message;showBackup();break;}
        if(index==4){if(backupItem_.managed){for(auto& c:backupCategories_){c.available=containsCategory(backupItem_.categories,c.id);c.selected=c.available;}backupPage_=BackupPage::RestoreContents;showBackup();}else backupQuestion("backup-apply",tr("RECOVER OLDER BACKUP?"),tr("Recover these files into a separate Restored folder? Existing saves are kept."));}
        else if(index==5){if(backupItem_.cloud)break;backupUpload_=true;backupPage_=BackupPage::Destination;startBackup("cloud-accounts");}
        else startBackup("backup-check");break;
    case BackupPage::Destination:{
        const bool local=!backupUpload_ && backupListMode_!="cloud";if(local && index==0){backupDestination_.clear();backupPage_=BackupPage::Create;showBackup();break;}
        const auto n=index-(local?1:0);if(n>=backupAccounts_.size()){backupPage_=BackupPage::Accounts;startBackup("cloud-accounts");break;}
        if(backupListMode_=="cloud"){backupListAccount_=backupAccounts_[n].id;startBackup("backup-list-cloud");}
        else{backupDestination_=backupAccounts_[n].id;if(backupUpload_)backupQuestion("backup-send",tr("UPLOAD BACKUP?"),backupAccounts_[n].name);else{backupPage_=BackupPage::Create;showBackup();}}break;}
    case BackupPage::Accounts:
        if(index==0){backupPage_=BackupPage::Providers;showBackup();}else if(index-1<backupAccounts_.size()){backupAccount_=backupAccounts_[index-1];backupPage_=BackupPage::Account;showBackup();}break;
    case BackupPage::Account:
        if(index==0)startBackup("cloud-test");else if(index==1){textPurpose_=TextPurpose::BackupAccountRename;textEntry_.open(tr("ACCOUNT NAME"),backupAccount_.name,false,80);}
        else if(index==3)backupQuestion("cloud-disconnect",tr("DISCONNECT ACCOUNT?"),tr("Remove this account from RetroRun? Files in cloud storage are kept."));
        else{backupProvider_={};for(const auto& p:backupProviders_)if(p.id==backupAccount_.provider)backupProvider_=p;if(backupProvider_.id.empty()){notify("Reconnecting this provider is not supported yet.",true);break;}if(backupProvider_.browser){pugi::xml_document d;d.append_child("account");std::ostringstream s;d.save(s,"",pugi::format_raw);startBackup("cloud-reconnect",s.str());}else{backupFriendly_=backupAccount_.name;backupAddress_.clear();backupUser_.clear();backupPage_=BackupPage::AccountForm;showBackup();}}break;
    case BackupPage::Providers:
        if(index<backupProviders_.size()){backupProvider_=backupProviders_[index];backupAccount_={};backupFriendly_=backupProvider_.name;backupAddress_.clear();backupUser_.clear();backupPassword_.clear();backupPort_="22";
            if(backupProvider_.browser){pugi::xml_document d;auto a=d.append_child("account");a.append_attribute("provider")=backupProvider_.id.c_str();a.append_attribute("name")=backupFriendly_.c_str();std::ostringstream s;d.save(s,"",pugi::format_raw);startBackup("cloud-add",s.str());}
            else{backupPage_=BackupPage::AccountForm;showBackup();}}break;
    case BackupPage::AccountForm:
        if(index<5){backupField_=int(index);textPurpose_=TextPurpose::BackupAccountField;const std::string names[]{"ACCOUNT NAME","SERVER ADDRESS","PORT","USERNAME","PASSWORD"};const std::string fields[]{backupFriendly_,backupAddress_,backupPort_,backupUser_,backupPassword_};textEntry_.open(tr(names[index].c_str()),fields[index],index==4,index==4?1024:index==0?80:256);}
        else{pugi::xml_document d;auto a=d.append_child("account");a.append_attribute("provider")=backupProvider_.id.c_str();a.append_attribute("name")=backupFriendly_.c_str();a.append_attribute("host")=backupAddress_.c_str();a.append_attribute("address")=backupAddress_.c_str();a.append_attribute("port")=backupPort_.c_str();a.append_attribute("username")=backupUser_.c_str();a.append_attribute("password")=backupPassword_.c_str();std::ostringstream s;d.save(s,"",pugi::format_raw);auto secret=s.str();startBackup(backupAccount_.id.empty()?"cloud-add":"cloud-reconnect",secret);std::fill(secret.begin(),secret.end(),'\0');backupPassword_.clear();}break;
    default:break;
    }return true;
}
bool Application::handleBackupText(const std::string& value){
    if(textPurpose_==TextPurpose::BackupAccountRename){backupFriendly_=value;startBackup("cloud-rename");return true;}
    if(textPurpose_!=TextPurpose::BackupAccountField)return false;
    if(backupField_==2 && backupProvider_.id=="sftp"){
        unsigned port=0;
        const auto end=value.data()+value.size();
        const auto parsed=std::from_chars(value.data(),end,port);
        if(parsed.ec!=std::errc{} || parsed.ptr!=end || port==0 || port>65535){
            textEntry_.showError(tr("Enter a port from 1 to 65535"));
            return false;
        }
    }
    std::string* fields[]{&backupFriendly_,&backupAddress_,&backupPort_,&backupUser_,&backupPassword_};if(backupField_>=0 && backupField_<5)*fields[backupField_]=value;showBackup();optionsMenu_.setUtilitySelection(backupField_);return true;
}
void Application::updateBackupProgress(){
    if((utility_!=Utility::BackupBusy && utility_!=Utility::BackupConfirm) || !serviceJob_.running())return;idle_.reset(SDL_GetTicks());
    if(backupEvent_!=serviceJob_.eventRevision()){
        backupEvent_=serviceJob_.eventRevision();backupProgress_=UINT64_MAX;pugi::xml_document d;if(d.load_string(serviceJob_.event().c_str())){auto e=d.child("event");const std::string stage=e.attribute("stage").value();backupPhase_=tr(e.attribute("label").value());backupCommit_=stage=="commit" || stage=="recovering";
            if(stage=="browser"){backupPhase_="browser";backupPage_=BackupPage::Busy;optionsMenu_.openUtilityText(tr("CONNECT CLOUD ACCOUNT"),std::string(tr("On your computer, open a terminal and run:"))+"\n\n"+e.attribute("command").value()+"\n\n"+tr("Keep it open. In your browser, open:")+"\n"+e.attribute("url").value()+"\n\n"+tr("Waiting for authorization... B: Cancel"));redraw_=true;return;}
            if(stage=="choice"){backupPage_=BackupPage::Choice;backupChoices_.clear();backupChoiceLabels_.clear();for(auto o:e.children("option")){backupChoices_.push_back(o.attribute("value").value());backupChoiceLabels_.push_back(o.attribute("label").value());}optionsMenu_.openUtility(backupPhase_,backupChoiceLabels_);redraw_=true;return;}
            if(stage=="trust"){backupPage_=BackupPage::Trust;utility_=Utility::BackupConfirm;optionsMenu_.openUtilityQuestion(tr("TRUST THIS SERVER?"),std::string(tr("Verify these fingerprints with your server administrator:"))+"\n"+e.attribute("fingerprints").value(),tr("Trust"),7);redraw_=true;return;}
        }
    }
    if(backupPage_!=BackupPage::Busy || backupPhase_=="browser")return;
    const auto done=serviceJob_.transferred(),total=serviceJob_.transferTotal();if(done==backupProgress_)return;backupProgress_=done;
    std::vector<std::string> rows{backupPhase_};if(total)rows.push_back(backupSize(done)+" / "+backupSize(total));if(serviceJob_.transferRate())rows.push_back(backupSize(serviceJob_.transferRate())+"/s");rows.push_back(tr(backupCommit_?"Finishing restore. Please wait...":"B: Cancel"));
    optionsMenu_.openUtility(tr("BACKUP & RESTORE"),std::move(rows),false);optionsMenu_.setUtilityProgress(total?double(done)/total:-1);redraw_=true;
}
