#include "Application.h"
#include "i18n/Messages.h"
#include <algorithm>
#include <ctime>
#include <iostream>

void Application::openBackup(){
    serviceJob_.stop();utility_=Utility::BackupMenu;
    optionsMenu_.openUtility(tr("BACKUP & RESTORE"),{tr("Create local backup"),tr("Restore local backup"),tr("Restore remote backup (HTTPS)")});
}
void Application::openBackupRoots(bool source){
    prepareStorageRoots();backupRoots_=storageRoots_;
    std::vector<StorageEntry> extra{{configDirectory_,tr("Launcher configuration"),true}};
#ifdef __linux__
    for(const auto* directory:{"/storage/saves","/storage/states","/storage/screenshots","/storage/backups"})extra.push_back({directory,directory,true});
#endif
    for(auto& item:discoverStorageRoots(extra))if(std::none_of(backupRoots_.begin(),backupRoots_.end(),[&](const auto& old){return old.path==item.path;}))backupRoots_.push_back(std::move(item));
    std::vector<std::string> rows;for(const auto& item:backupRoots_)rows.push_back(item.name.empty()?item.path.string():item.name);
    utility_=source?Utility::BackupSourceRoot:Utility::BackupTargetRoot;
    const bool selectable=!rows.empty();if(rows.empty())rows.push_back(tr("No storage folders available"));
    optionsMenu_.openUtility(tr(source?"BACKUP SOURCE":"BACKUP DESTINATION"),std::move(rows),selectable);
}
void Application::startBackup(const std::string& operation){
    serviceJob_.stop();serviceOperation_=operation;utility_=Utility::BackupBusy;
    optionsMenu_.openUtility(tr("BACKUP & RESTORE"),{tr(operation=="backup-inspect"?"Reading backup manifest...":operation=="backup-export"?"Creating backup...":"Validating and restoring files..."),tr("B cancels. Existing files are replaced only after validation.")},false);
    std::vector<std::string> args{"--operation",operation};
    if(operation=="backup-export")args.insert(args.end(),{"--root",backupSourceRoot_.string(),"--path",backupSourceFolder_,"--target-root",backupTargetRoot_.string(),"--destination",backupName_});
    else{args.insert(args.end(),{"--manifest",backupManifest_});if(operation=="backup-restore")args.insert(args.end(),{"--target-root",backupTargetRoot_.string(),"--path",backupSelection_,"--overwrite","true","--key",backupManifestHash_});}
    if(!serviceJob_.start(systemServiceExecutable_,std::move(args),{},3600)){utility_=Utility::BackupResult;optionsMenu_.openUtility(tr("BACKUP & RESTORE"),{tr(serviceJob_.error().c_str())},false);}
}
void Application::handleBackupReply(pugi::xml_node root){
    if(!serviceJob_.succeeded() || *root.attribute("error").value()){
        utility_=Utility::BackupResult;const auto message=*root.attribute("error").value()?root.attribute("error").value():serviceJob_.error().c_str();
        // Backend messages are sanitized and do not contain remote URLs/secrets.
        std::cerr<<"Backup request failed ("<<serviceOperation_<<"): "<<message<<'\n';
        optionsMenu_.openUtility(tr("BACKUP & RESTORE"),{tr(message)},false);return;
    }
    if(serviceOperation_=="backup-inspect"){
        backupManifestHash_=root.attribute("manifestHash").value();backupFiles_.clear();std::vector<std::string> rows{tr("Restore entire backup"),tr("Select a folder...")};
        for(auto file:root.children("file")){if(backupFiles_.size()>=4096)break;backupFiles_.push_back(file.attribute("path").value());rows.push_back(backupFiles_.back());}
        utility_=Utility::BackupContents;
        if(backupFiles_.empty()){rows={tr("No files in backup")};optionsMenu_.openUtility(tr("BACKUP CONTENTS"),std::move(rows),false);}
        else optionsMenu_.openUtility(tr("BACKUP CONTENTS"),std::move(rows));return;
    }
    utility_=Utility::BackupResult;searchDirty_=activityDirty_=true;
    optionsMenu_.openUtility(tr("BACKUP & RESTORE"),{tr(serviceOperation_=="backup-export"?"Backup completed":"Restore completed"),std::to_string(root.attribute("count").as_uint())+" "+tr("items")},false);
}
bool Application::handleBackupUtility(OptionsMenu::Request request){
    using Request=OptionsMenu::Request;
    const bool owned=utility_==Utility::BackupMenu || utility_==Utility::BackupSourceRoot || utility_==Utility::BackupTargetRoot || utility_==Utility::BackupContents || utility_==Utility::BackupConfirm || utility_==Utility::BackupBusy || utility_==Utility::BackupResult;
    if(!owned)return false;
    if(request==Request::UtilityBack){if(utility_==Utility::BackupMenu){utility_=Utility::None;optionsMenu_.close();}else openBackup();return true;}
    if(request==Request::ConfirmUtility && utility_==Utility::BackupConfirm){startBackup(backupExport_?"backup-export":"backup-restore");return true;}
    if(request!=Request::UtilitySelect || serviceJob_.running())return true;
    const auto selected=static_cast<std::size_t>(optionsMenu_.utilitySelection());
    if(utility_==Utility::BackupMenu){
        backupExport_=selected==0;backupSelection_.clear();
        if(backupExport_)openBackupRoots(true);
        else{textPurpose_=selected==1?TextPurpose::BackupLocalManifest:TextPurpose::BackupRemoteManifest;
            textEntry_.open(tr(selected==1?"LOCAL MANIFEST PATH":"REMOTE MANIFEST HTTPS URL"),selected==1?"/storage/backups/backup/manifest.xml":"https://",false,1024);}
    }else if(utility_==Utility::BackupSourceRoot && selected<backupRoots_.size()){
        backupSourceRoot_=backupRoots_[selected].path;textPurpose_=TextPurpose::BackupSourceFolder;
        textEntry_.open(tr("FOLDER WITHIN SOURCE (EMPTY = ALL)"),{},false,1024);
    }else if(utility_==Utility::BackupTargetRoot && selected<backupRoots_.size()){
        backupTargetRoot_=backupRoots_[selected].path;
        if(backupExport_){textPurpose_=TextPurpose::BackupName;textEntry_.open(tr("NEW BACKUP FOLDER NAME"),"backup-"+std::to_string(std::time(nullptr)),false,255);}
        else{
            utility_=Utility::BackupConfirm;optionsMenu_.openUtilityQuestion(tr("RESTORE BACKUP?"),
                std::string(tr("Restore selected files into:"))+" "+backupTargetRoot_.string()+"\n"+tr("Existing files with the same names will be replaced after validation. Other files are kept."),tr("Restore"));
        }
    }else if(utility_==Utility::BackupContents){
        if(selected==1){textPurpose_=TextPurpose::BackupFolderSelection;textEntry_.open(tr("FOLDER WITHIN BACKUP"),{},false,1024);}
        else if(selected==0 || selected-2<backupFiles_.size()){backupSelection_=selected==0?"":backupFiles_[selected-2];openBackupRoots(false);}
    }
    return true;
}
bool Application::handleBackupText(const std::string& value){
    switch(textPurpose_){
    case TextPurpose::BackupLocalManifest:case TextPurpose::BackupRemoteManifest:backupManifest_=value;startBackup("backup-inspect");break;
    case TextPurpose::BackupSourceFolder:backupSourceFolder_=value;openBackupRoots(false);break;
    case TextPurpose::BackupFolderSelection:backupSelection_=value;openBackupRoots(false);break;
    case TextPurpose::BackupName:
        backupName_=value;utility_=Utility::BackupConfirm;
        optionsMenu_.openUtilityQuestion(tr("CREATE BACKUP?"),backupSourceRoot_.string()+"/"+backupSourceFolder_+"\n"+tr("Copy the selected data into:")+" "+(backupTargetRoot_/value).string(),tr("Create"));break;
    default:return false;
    }
    return true;
}
