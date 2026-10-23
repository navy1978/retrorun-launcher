#include "Application.h"
#include "i18n/Messages.h"
#include <pugixml.hpp>
void Application::openCoreUpdates(const std::string& operation){
    serviceJob_.stop();serviceOperation_=operation;utility_=Utility::CoreUpdateList;
    std::vector<std::string> arguments{"--operation",operation,"--systems",systemsConfigPath_.string(),"--manifest",(configDirectory_/"core-updates.xml").string(),"--preferences",(configDirectory_/"retrorun-profiles.xml").string()};
    if(operation!="cores-status"){
        if(coreUpdateSelected_<0 || static_cast<std::size_t>(coreUpdateSelected_)>=coreUpdates_.size())return;
        const auto& item=coreUpdates_[coreUpdateSelected_];arguments.insert(arguments.end(),{"--system",item.system,"--core",item.file});
    }
    optionsMenu_.openUtility(tr("CORE MANAGER"),{tr(operation=="cores-install"?"Downloading and validating core...":"Please wait...")},false);
    if(!serviceJob_.start(systemServiceExecutable_,std::move(arguments),{},360))optionsMenu_.openUtility(tr("CORE MANAGER"),{tr(serviceJob_.error().c_str())},false);
}
void Application::handleCoreUpdateReply(pugi::xml_node root){
    if(serviceOperation_!="cores-status"){if(*root.attribute("warning").value())notify(root.attribute("warning").value(),true);else notify("Core operation completed");openCoreUpdates();return;}
    coreUpdates_.clear();std::vector<std::string> rows,values;
    for(auto item:root.children("core")){
        coreUpdates_.push_back({item.attribute("system").value(),item.attribute("systemName").value(),item.attribute("file").value(),item.attribute("version").value(),item.attribute("installedVersion").value(),item.attribute("stable").as_bool(),item.attribute("override").as_bool(),item.attribute("rollback").as_bool(),item.attribute("update").as_bool()});
        const auto& core=coreUpdates_.back();rows.push_back((core.title.empty()?core.system:core.title)+" · "+core.file);
        values.push_back(core.override?(core.installedVersion.empty()?tr("User override"):core.installedVersion):tr(core.stable?"Stable":"Not installed"));
    }
    if(rows.empty())rows.push_back(tr("No compatible cores configured"));
    utility_=Utility::CoreUpdateList;optionsMenu_.openUtility(tr("CORE MANAGER"),std::move(rows),!coreUpdates_.empty());optionsMenu_.setUtilityValues(std::move(values),{});optionsMenu_.setUtilitySelection(coreUpdateSelected_);
}
bool Application::handleCoreUpdateUtility(OptionsMenu::Request request){
    using Request=OptionsMenu::Request;
    if(utility_!=Utility::CoreUpdateList && utility_!=Utility::CoreUpdateActions && utility_!=Utility::CoreUpdateConfirm)return false;
    if(request==Request::UtilityBack){
        if(serviceJob_.running())return true;
        if(utility_==Utility::CoreUpdateList){utility_=Utility::None;optionsMenu_.openSettings(settings_.language,10);}else openCoreUpdates();return true;
    }
    if(request==Request::ConfirmUtility && utility_==Utility::CoreUpdateConfirm){openCoreUpdates(pendingCoreUpdateOperation_);return true;}
    if(request!=Request::UtilitySelect)return true;
    if(serviceJob_.running())return true;
    const auto selected=static_cast<std::size_t>(optionsMenu_.utilitySelection());
    if(utility_==Utility::CoreUpdateList){
        if(selected>=coreUpdates_.size())return true;coreUpdateSelected_=static_cast<int>(selected);const auto& core=coreUpdates_[selected];
        std::vector<std::string> rows;coreUpdateActions_.clear();
        if(core.update){rows.push_back(tr("Install update")+std::string(" · ")+core.version);coreUpdateActions_.push_back("cores-install");}
        if(core.rollback){rows.push_back(tr("Restore previous core"));coreUpdateActions_.push_back("cores-rollback");}
        if(core.override && core.stable){rows.push_back(tr("Use stable core"));coreUpdateActions_.push_back("cores-restore");}
        if(rows.empty())rows.push_back(tr("No update source configured"));
        utility_=Utility::CoreUpdateActions;optionsMenu_.openUtility(core.file,std::move(rows),!coreUpdateActions_.empty());
    }else if(utility_==Utility::CoreUpdateActions && selected<coreUpdateActions_.size()){
        pendingCoreUpdateOperation_=coreUpdateActions_[selected];utility_=Utility::CoreUpdateConfirm;
        optionsMenu_.openUtilityQuestion(tr("CORE MANAGER"),tr(pendingCoreUpdateOperation_=="cores-install"?"Download and apply this core update? The stable core is kept.":"Restore the selected core? Save states may require the original core version."),tr("Apply"));
    }
    return true;
}
