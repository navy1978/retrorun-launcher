#include "Application.h"
#include "i18n/Messages.h"
#include <algorithm>
#include <sstream>
#include <pugixml.hpp>
namespace fs=std::filesystem;
namespace {
std::string readableBytes(std::uint64_t bytes){
    const char* units[]={"B","KiB","MiB","GiB","TiB"};unsigned unit=0;double value=bytes;
    while(value>=1024 && unit<4){value/=1024;++unit;}
    std::ostringstream output;output.setf(std::ios::fixed);output.precision(unit?1:0);output<<value<<' '<<units[unit];return output.str();
}
}
void Application::startFileRequest(const std::string& operation,const fs::path& path,const fs::path& destination,bool overwrite){
    serviceJob_.stop();serviceOperation_=operation;utility_=Utility::FileBusy;
    std::vector<std::string> progress{tr("Please wait...")};
    if(!fileTasks_.empty())progress={tr(operation=="files-copy"?"Copying file...":operation=="files-move"?"Moving file...":"Deleting item..."),path.filename().string(),std::to_string(fileCompleted_+1)+" / "+std::to_string(fileCompleted_+fileTasks_.size())};
    if(operation=="files-extract")progress={tr("Extracting archive..."),path.filename().string(),tr("B: Cancel")};
    fileProgress_=UINT64_MAX;
    optionsMenu_.openUtility(tr("FILE MANAGER"),std::move(progress),false);optionsMenu_.setUtilityFullScreen();
    const auto& sourceRoot=fileTasks_.empty()?storageRoot_:fileTasks_.front().root;
    std::vector<std::string> args{"--operation",operation,"--root",sourceRoot.string(),"--path",path.empty()?".":path.lexically_relative(sourceRoot).string()};
    if(operation=="files-delete")args.insert(args.end(),{"--recursive","true"});
    if(!destination.empty())args.insert(args.end(),{"--target-root",storageRoot_.string(),"--destination",destination.lexically_relative(storageRoot_).string(),"--overwrite",overwrite?"true":"false"});
    if(!serviceJob_.start(systemServiceExecutable_,std::move(args),{},3600,false,operation=="files-extract")){
        if(operation=="files-extract"){handleFileReply({});return;}
        fileTasks_.clear();utility_=Utility::File;optionsMenu_.openUtility(tr("FILE MANAGER"),{tr(serviceJob_.error().c_str())},false);optionsMenu_.setUtilityFullScreen();
    }
}
void Application::updateFileProgress(){
    if(utility_!=Utility::FileBusy || serviceOperation_!="files-extract" || !serviceJob_.running())return;
    const auto bytes=serviceJob_.transferred();if(bytes==fileProgress_)return;fileProgress_=bytes;
    optionsMenu_.openUtility(tr("FILE MANAGER"),{tr("Extracting archive..."),readableBytes(bytes),tr("B: Cancel")},false);optionsMenu_.setUtilityFullScreen();redraw_=true;
}
void Application::refreshFileRows(){
    utility_=Utility::Folder;std::vector<std::string> rows;std::vector<FileRowIcon> icons;
    for(const auto& item:storageListing_.entries){
        const bool marked=std::find(fileMarked_.begin(),fileMarked_.end(),item.path)!=fileMarked_.end();
        rows.push_back(item.name);icons.push_back(item.directory?FileRowIcon::Folder:marked?FileRowIcon::Marked:FileRowIcon::File);
    }
    const bool selectable=!rows.empty();if(rows.empty())rows.push_back(tr("Empty folder"));
    auto title=storageFolder_.filename().string();if(storageListing_.partial)title+=" · "+std::string(tr("Partial listing"));
    title+=" · "+std::to_string(fileMarked_.size())+" "+tr("selected")+" · "+tr("Y: Select");
    optionsMenu_.openUtility(std::move(title),std::move(rows),selectable);optionsMenu_.setUtilityIcons(std::move(icons));optionsMenu_.setUtilityFullScreen();
}
void Application::handleFileReply(pugi::xml_node root){
    if(!root || !serviceJob_.succeeded() || *root.attribute("error").value()){
        const auto* error=root.attribute("error").value();
        const auto message=*error?std::string(error):serviceJob_.error().empty()?"Invalid service response":serviceJob_.error();
        if(serviceOperation_=="files-extract" && !fileTasks_.empty()){
            const auto name=fileTasks_.front().destination.filename().string();
            fileTasks_.clear();refreshFileRows();optionsMenu_.setUtilitySelection(fileReturnSelection_);
            textPurpose_=TextPurpose::FileExtractFolder;
            textEntry_.open(tr("EXTRACT TO FOLDER"),name,false,255);
            textEntry_.showError(tr(message.c_str()));redraw_=true;return;
        }
        fileTasks_.clear();notify(message,true);
        if(serviceOperation_=="files-list"){storageListing_={};refreshFileRows();}else showStorageFolder();return;
    }
    if(serviceOperation_=="files-list"){
        storageListing_={};storageListing_.partial=root.attribute("partial").as_bool();
        for(auto item:root.children("entry")){
            if(storageListing_.entries.size()>=4096)break;
            const auto name=std::string(item.attribute("name").value());
            if(name.empty() || name=="." || name==".." || name.find('/')!=std::string::npos)continue;
            storageListing_.entries.push_back({storageFolder_/name,name,item.attribute("directory").as_bool()});
        }
        const auto focused=std::find_if(storageListing_.entries.begin(),storageListing_.entries.end(),[&](const auto& entry){return entry.path==fileSelected_;});
        if(focused!=storageListing_.entries.end())fileReturnSelection_=static_cast<int>(focused-storageListing_.entries.begin());
        refreshFileRows();optionsMenu_.setUtilitySelection(fileReturnSelection_);return;
    }
    if(serviceOperation_=="files-size" || serviceOperation_=="files-stat"){
        utility_=Utility::File;optionsMenu_.openUtility(tr("FILE DETAILS"),{fileSelected_.filename().string(),fileSelected_.string(),
            tr("Format")+std::string(": ")+(root.attribute("directory").as_bool()?tr("Folder"):fileSelected_.extension().empty()?tr("Unknown"):fileSelected_.extension().string()),
            tr("Size")+std::string(": ")+readableBytes(root.attribute("bytes").as_ullong())+(root.attribute("partial").as_bool()?" ("+std::string(tr("Partial"))+")":"")},false);
        optionsMenu_.setUtilityFullScreen();return;
    }
    if(serviceOperation_=="files-text"){
        std::vector<std::string> lines;std::istringstream input(root.child("text").text().as_string());std::string line;
        while(std::getline(input,line) && lines.size()<8192){if(!line.empty() && line.back()=='\r')line.pop_back();if(line.empty())line=" ";lines.push_back(std::move(line));}
        if(lines.empty())lines.push_back(tr("Empty file"));if(root.attribute("partial").as_bool())lines.push_back(tr("Preview truncated"));
        utility_=Utility::FileText;optionsMenu_.openUtility(fileSelected_.filename().string(),std::move(lines),false);optionsMenu_.setUtilityFullScreen();return;
    }
    if(!fileTasks_.empty()){++fileCompleted_;fileTasks_.erase(fileTasks_.begin());}
    if(!fileTasks_.empty()){runNextFileOperation();return;}
    if(fileCut_){fileClipboard_.clear();fileCut_=false;}
    fileMarked_.clear();searchDirty_=true;activityDirty_=true;notify("File operation completed");showStorageFolder();
}
void Application::showFileContents(){
    auto extension=fileSelected_.extension().string();std::transform(extension.begin(),extension.end(),extension.begin(),[](unsigned char c){return std::tolower(c);});
    if(extension==".png" || extension==".jpg" || extension==".jpeg" || extension==".bmp"){
        utility_=Utility::FileImage;optionsMenu_.openUtility(fileSelected_.filename().string(),{},false);optionsMenu_.setUtilityFullScreen();optionsMenu_.setUtilityImage(fileSelected_);
    }else if(extension.empty() || extension==".txt" || extension==".log" || extension==".cfg" || extension==".conf" || extension==".ini" || extension==".xml" || extension==".json" || extension==".md" || extension==".sh" || extension==".csv")startFileRequest("files-text",fileSelected_);
    else showFileDetails();
}
void Application::showFileDetails(){
    const auto found=std::find_if(storageListing_.entries.begin(),storageListing_.entries.end(),[&](const auto& item){return item.path==fileSelected_;});
    if(found!=storageListing_.entries.end())startFileRequest(found->directory?"files-size":"files-stat",fileSelected_);
}
void Application::openFileActions(){
    fileReturnSelection_=optionsMenu_.utilitySelection();fileFolderSelection_[storageFolder_.string()]=fileReturnSelection_;
    const auto selected=static_cast<std::size_t>(fileReturnSelection_);fileSelected_.clear();fileActions_.clear();std::vector<std::string> labels;
    const auto add=[&](const char* action,const char* label){fileActions_.push_back(action);labels.push_back(tr(label));};
    if(selected<storageListing_.entries.size()){
        fileSelected_=storageListing_.entries[selected].path;
        if(!storageListing_.entries[selected].directory){
            auto ext=fileSelected_.extension().string();std::transform(ext.begin(),ext.end(),ext.begin(),[](unsigned char c){return std::tolower(c);});
            if(fileMarked_.empty() && (ext==".zip" || ext==".7z" || ext==".rar"))add("extract","Extract archive");
        }
        add("copy","Copy");add("move","Move");
        if(fileMarked_.empty())add("rename","Rename");
        add("delete","Delete");add("details","Details");
        if(!storageListing_.entries[selected].directory)add("text","View as text");
    }
    if(!fileClipboard_.empty())add("paste","Paste here");
    add("mkdir","New folder");add("create","New text file");
    if(selected<storageListing_.entries.size())add("mark","Select / Deselect");
    if(!storageListing_.entries.empty())add("select-all","Select all");
    if(!fileMarked_.empty())add("clear-selection","Deselect all");
    utility_=Utility::FileActions;optionsMenu_.openUtility(tr("FILE OPTIONS"),std::move(labels));optionsMenu_.setUtilityFullScreen();
}
void Application::runNextFileOperation(){
    if(fileTasks_.empty()){refreshFileRows();return;}
    const auto task=fileTasks_.front();startFileRequest(task.operation,task.path,task.destination,task.overwrite);
}
bool Application::handleFileKey(SDL_Keycode key){
    if(utility_!=Utility::Folder || optionsMenu_.page()!=OptionsMenu::Page::Utility)return false;
    if(key==SDLK_x || key==SDLK_f){openFileActions();return true;}
    if(key==SDLK_y){
        const auto selected=static_cast<std::size_t>(optionsMenu_.utilitySelection());
        if(selected<storageListing_.entries.size()){
            const auto& item=storageListing_.entries[selected];
            auto found=std::find(fileMarked_.begin(),fileMarked_.end(),item.path);
            if(found==fileMarked_.end())fileMarked_.push_back(item.path);else fileMarked_.erase(found);
            refreshFileRows();optionsMenu_.setUtilitySelection(static_cast<int>(selected));
        }
        return true;
    }
    return false;
}
bool Application::handleFileUtility(OptionsMenu::Request request){
    using Request=OptionsMenu::Request;
    const auto selected=static_cast<std::size_t>(optionsMenu_.utilitySelection());
    if(utility_==Utility::FileExit){
        if(request==Request::UtilityBack){refreshFileRows();optionsMenu_.setUtilitySelection(fileReturnSelection_);return true;}
        if(request==Request::ConfirmUtility){fileMarked_.clear();fileClipboard_.clear();fileCut_=false;utility_=Utility::None;optionsMenu_.close();return true;}
    }
    if(request==Request::UtilityBack && utility_==Utility::Folder && storageFolder_==storageRoot_ && fileManagerDirect_){
        fileReturnSelection_=optionsMenu_.utilitySelection();utility_=Utility::FileExit;
        optionsMenu_.openUtilityQuestion(tr("FILE MANAGER"),tr("Exit File Manager?"),tr("Exit"));return true;
    }
    if(utility_==Utility::FileText || utility_==Utility::File || utility_==Utility::FileImage || utility_==Utility::FileActions || utility_==Utility::FileConfirm){
        if(request==Request::UtilityBack){fileTasks_.clear();refreshFileRows();optionsMenu_.setUtilitySelection(fileReturnSelection_);return true;}
    }
    if(utility_==Utility::FileConfirm && request==Request::ConfirmUtility){fileCompleted_=0;runNextFileOperation();return true;}
    if(request!=Request::UtilitySelect)return false;
    if(utility_==Utility::Folder){
        if(selected>=storageListing_.entries.size())return true;
        fileReturnSelection_=static_cast<int>(selected);const auto item=storageListing_.entries[selected];fileSelected_=item.path;
        if(item.directory){fileFolderSelection_[storageFolder_.string()]=static_cast<int>(selected);storageFolder_=item.path;fileReturnSelection_=fileFolderSelection_[storageFolder_.string()];showStorageFolder();}else showFileContents();return true;
    }
    if(utility_!=Utility::FileActions || selected>=fileActions_.size())return false;
    const auto action=fileActions_[selected];
    if(action=="mark" || action=="select-all" || action=="clear-selection"){
        if(action=="clear-selection")fileMarked_.clear();
        else if(action=="select-all"){
            fileMarked_.clear();for(const auto& item:storageListing_.entries)fileMarked_.push_back(item.path);
        }else{
            auto found=std::find(fileMarked_.begin(),fileMarked_.end(),fileSelected_);
            if(found==fileMarked_.end())fileMarked_.push_back(fileSelected_);else fileMarked_.erase(found);
        }
        refreshFileRows();optionsMenu_.setUtilitySelection(fileReturnSelection_);
    }else if(action=="copy" || action=="move"){
        fileClipboard_.clear();fileClipboardRoot_=storageRoot_;fileCut_=action=="move";
        for(const auto& item:storageListing_.entries)if(fileMarked_.empty()?item.path==fileSelected_:std::find(fileMarked_.begin(),fileMarked_.end(),item.path)!=fileMarked_.end())fileClipboard_.push_back(item);
        refreshFileRows();optionsMenu_.setUtilitySelection(fileReturnSelection_);notify("Select destination folder, then choose Paste here");
    }else if(action=="extract"){
        textPurpose_=TextPurpose::FileExtractFolder;textEntry_.open(tr("EXTRACT TO FOLDER"),fileSelected_.stem().string(),false,255);
    }else if(action=="rename" || action=="mkdir" || action=="create"){
        textPurpose_=action=="rename"?TextPurpose::FileRename:action=="mkdir"?TextPurpose::FileNewFolder:TextPurpose::FileNewText;
        textEntry_.open(tr(action=="rename"?"RENAME":"NEW NAME"),action=="rename"?fileSelected_.filename().string():action=="create"?"new.txt":"",false,255);
    }else if(action=="details")showFileDetails();
    else if(action=="text")startFileRequest("files-text",fileSelected_);
    else if(action=="delete" || action=="paste"){
        fileTasks_.clear();
        if(action=="delete"){
            if(fileMarked_.empty())fileTasks_.push_back({"files-delete",storageRoot_,fileSelected_,{},false});
            else for(const auto& path:fileMarked_)fileTasks_.push_back({"files-delete",storageRoot_,path,{},false});
        }else for(const auto& item:fileClipboard_)fileTasks_.push_back({fileCut_?"files-move":"files-copy",fileClipboardRoot_,item.path,storageFolder_/item.name,true});
        utility_=Utility::FileConfirm;
        optionsMenu_.openUtilityQuestion(tr("FILE MANAGER"),tr(action=="delete"?"Permanently delete the selected items? All files and subfolders inside selected folders will also be deleted. This cannot be undone.":"Paste here and replace files with the same names?"),tr(action=="delete"?"Delete":"Paste"));optionsMenu_.setUtilityFullScreen();
    }
    return true;
}
