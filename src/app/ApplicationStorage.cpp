#include "Application.h"
#include "model/DeviceCapabilities.h"
#include "config/ESSystemsParser.h"
#include "i18n/Messages.h"
#include <algorithm>
#include <sstream>
#include <iostream>
#include <iomanip>
#include <unistd.h>

namespace {
std::string cardId(const GameStorage& card){return (card.volumeRoot.empty()?card.root:card.volumeRoot).filename().string();}
bool approved(const std::string& approvals,const std::string& id){
    std::istringstream input(approvals);std::string entry;while(input>>entry)if(entry==id)return true;return false;
}
}
void Application::refreshGameStorages(){
    const auto detected=GameStorages::discover();gameStorages_.clear();populatedStorages_.clear();storageChoices_.clear();
    configuredSystems_=baseSystems_;systemsConfigPath_=originalSystemsConfigPath_;gameStorageReadOnly_=false;gameStorageAvailable_=true;
    if(detected.empty()||detected.front().id!="sd1"){storagePicker_=false;activeStorageLabel_.clear();systemList_.setStorageLabel({});return;}
    for(const auto& card:detected){
        if(card.foreign&&!approved(settings_.approvedReadOnlyCards,cardId(card))){
            if(declinedForeignCard_!=cardId(card))pendingForeignStorage_=card;
            continue;
        }
        gameStorages_.push_back(card);
    }
    populatedStorages_=GameStorages::containingGames(gameStorages_,baseSystems_,configDirectory_);
    const auto& choices=populatedStorages_.empty()?gameStorages_:populatedStorages_;
    auto chosen=std::find_if(choices.begin(),choices.end(),[&](const auto& card){return card.id==settings_.gameStorage;});
    const auto games=chosen==choices.end()?choices.front():*chosen;
    auto bios=games;
    const bool staleSecondary=currentDeviceCapabilities().singleSdSlot() && settings_.biosStorage=="sd2" &&
        std::none_of(gameStorages_.begin(),gameStorages_.end(),[](const auto& card){return card.id=="sd2";});
    if(settings_.biosStorage!="auto" && !staleSecondary){
        const auto found=std::find_if(gameStorages_.begin(),gameStorages_.end(),[&](const auto& card){return card.id==settings_.biosStorage;});
        bios=found==gameStorages_.end()?GameStorage{settings_.biosStorage,settings_.biosStorage,"/storage/roms-sd2/unavailable",{},true,false}:*found;
    }
    for(auto& system:configuredSystems_)system=GameStorages::project(system,detected.front(),games,bios);
    configuredSystems_.erase(std::remove_if(configuredSystems_.begin(),configuredSystems_.end(),[](const auto& system){return system.path.empty();}),configuredSystems_.end());
    gameStorageReadOnly_=games.readOnly;activeStorageLabel_=std::string(tr(games.label.c_str()))+(games.readOnly?std::string(" · ")+tr("Read-only"):"");
    systemList_.setStorageLabel(activeStorageLabel_);
    if(games.id!="sd1"||bios.id!="sd1"){
        const auto active=configDirectory_/".storage-systems.cfg";
        try{GameStorages::writeSystems(originalSystemsConfigPath_,active,detected.front(),games,bios);systemsConfigPath_=active;}
        catch(const std::exception& error){
            configuredSystems_.clear();gameStorageReadOnly_=true;gameStorageAvailable_=false;
            activeStorageLabel_=std::string(tr(games.label.c_str()))+" · "+tr("Unavailable");systemList_.setStorageLabel(activeStorageLabel_);
            std::cerr<<"Storage selection unavailable: "<<error.what()<<'\n';
            notify("Cannot prepare game storage",true);
        }
    }
    for(const auto& card:populatedStorages_){System item;item.name="storage-"+card.id;item.fullName=tr(card.label.c_str());item.path=card.root.string();storageChoices_.push_back(std::move(item));}
}
void Application::showStoragePicker(){
    storagePicker_=storageChoices_.size()>1;
    systemList_.setStorageLabel(storagePicker_?std::string{}:activeStorageLabel_);
    if(storagePicker_){systemList_.setSystems(&storageChoices_);systemList_.selectSystem("storage-"+settings_.gameStorage);systemList_.setGameCount(std::nullopt);view_=View::Systems;}
    else systemList_.setSystems(&systems_);
    systemGameCountDirty_=true;redraw_=true;
}
void Application::chooseGameStorage(const std::string& name){
    if(scrapeJob_.running()||serviceJob_.running()){notify("Wait for the current operation to finish",true);return;}
    const auto id=name.rfind("storage-",0)==0?name.substr(8):name;
    if(std::none_of(populatedStorages_.begin(),populatedStorages_.end(),[&](const auto& card){return card.id==id;}))return;
    try{auto candidate=settings_;candidate.gameStorage=id;candidate.save(configDirectory_/"launcher.xml");settings_=std::move(candidate);}
    catch(const std::exception& error){notify(error.what(),true);return;}
    storageChosen_=true;storagePicker_=false;view_=View::Systems;refreshSystems(false);redraw_=true;
}
void Application::openBiosSource(){
    if(scrapeJob_.running()||serviceJob_.running()){notify("Wait for the current operation to finish",true);return;}
    utility_=Utility::BiosSource;
    biosSourceIds_={"auto","sd1"};std::vector<std::string> rows{tr("Auto (selected game card)"),"SD1"};
    const auto secondary=std::find_if(gameStorages_.begin(),gameStorages_.end(),[](const auto& card){return card.id=="sd2";});
    if(currentDeviceCapabilities().secondarySdSlot() || secondary!=gameStorages_.end()){
        biosSourceIds_.push_back("sd2");rows.push_back(secondary==gameStorages_.end()?"SD2":tr(secondary->label.c_str()));
    }
    const auto active=std::find(biosSourceIds_.begin(),biosSourceIds_.end(),settings_.biosStorage);
    const int selected=active==biosSourceIds_.end()?0:static_cast<int>(active-biosSourceIds_.begin());
    optionsMenu_.openUtility(tr("BIOS SOURCE"),std::move(rows));
    optionsMenu_.setUtilityActive(selected);optionsMenu_.setUtilitySelection(selected);
}
bool Application::canPrepareSd2() const {
    return currentDeviceCapabilities().secondarySdSlot() && access("/usr/lib/retrorun-os/retrorun-sd2",X_OK)==0;
}
void Application::offerForeignStorage(){
    if(sd2StartupPending_ && !canPrepareSd2())sd2StartupPending_=false;
    if(!pendingForeignStorage_){
        if(sd2StartupPending_&&!optionsMenu_.isOpen()&&!infoMenu_.isOpen()&&!serviceJob_.running()&&!scrapeJob_.running()){
            sd2StartupPending_=false;if(access("/usr/lib/retrorun-os/retrorun-sd2",X_OK)==0)startSd2Probe(true);
        }
        return;
    }
    if(optionsMenu_.isOpen()||infoMenu_.isOpen()||serviceJob_.running()||scrapeJob_.running())return;
    if(sd2StartupPending_&&access("/usr/lib/retrorun-os/retrorun-sd2",X_OK)==0){sd2StartupPending_=false;startSd2Probe(true);return;}
    utility_=Utility::ForeignStorage;
    optionsMenu_.openUtilityQuestion(tr("COMPATIBLE GAME CARD"),std::string(tr("A compatible external game card was detected."))+(sd2Distro_.empty()?"":"\n"+sd2Distro_)+"\n\n"+
        tr("Use it read-only? Original files stay unchanged. New saves and RetroRun data go to SD1.")+"\n\n"+
        tr("Only games supported by installed cores can be launched."),tr("Use read-only"),8);
    optionsMenu_.setUtilityFullScreen();
}
bool Application::handleStorageUtility(OptionsMenu::Request request){
    using Request=OptionsMenu::Request;
    if(utility_==Utility::Sd2Format)return true;
    if(utility_==Utility::Sd2Actions||utility_==Utility::Sd2Partitions||utility_==Utility::Sd2MountConfirm||utility_==Utility::Sd2Mount){
        if(request==Request::UtilityBack){if(utility_==Utility::Sd2Mount)serviceJob_.stop();utility_=Utility::None;optionsMenu_.close();return true;}
        if(request==Request::UtilitySelect&&utility_==Utility::Sd2Actions){
            if(optionsMenu_.utilitySelection()==0)showSd2Partitions();else if(sd2CanFormat_)confirmSd2Erase();return true;
        }
        if(request==Request::UtilitySelect&&utility_==Utility::Sd2Partitions){
            sd2Partition_=std::max(0,optionsMenu_.utilitySelection());if(sd2Partition_>=sd2Partitions_.size())return true;
            utility_=Utility::Sd2MountConfirm;
            optionsMenu_.openUtilityQuestion(tr("USE SD2 READ-ONLY?"),sd2Partitions_[sd2Partition_].second+"\n\n"+
                tr("Original files will stay unchanged. New saves and RetroRun data will be stored on SD1."),tr("Use read-only"),7);optionsMenu_.setUtilityFullScreen();return true;
        }
        if(request==Request::ConfirmUtility&&utility_==Utility::Sd2MountConfirm&&sd2Partition_<sd2Partitions_.size()){
            serviceOperation_="sd2-mount";utility_=Utility::Sd2Mount;optionsMenu_.openUtility(tr("SD2"),{tr("Mounting read-only...")},false);
            if(!serviceJob_.start(systemServiceExecutable_,{"--operation","sd2-mount","--token",sd2Token_,"--partition",sd2Partitions_[sd2Partition_].first},{},90,true))handleSd2Reply({});
        }
        return true;
    }
    if(utility_==Utility::Sd2Probe){if(request==Request::UtilityBack){serviceJob_.stop();utility_=Utility::None;optionsMenu_.close();}return true;}
    if(utility_==Utility::Sd2Result||utility_==Utility::Sd2Confirm||utility_==Utility::Sd2Erase){
        if(request==Request::UtilityBack){sd2Token_.clear();if(sd2Automatic_){utility_=Utility::None;optionsMenu_.close();}else openScripts();}
        else if(request==Request::ConfirmUtility&&utility_==Utility::Sd2Confirm)confirmSd2Erase();
        else if(request==Request::ConfirmUtility&&utility_==Utility::Sd2Erase){
            serviceJob_.stop();serviceOperation_="sd2-format";utility_=Utility::Sd2Format;sd2Formatting_=true;
            optionsMenu_.openUtilityText(tr("PREPARING SD2"),tr("Do not remove the card or turn off the device. Creating the partition, exFAT filesystem and game folders."));
            if(!serviceJob_.start(systemServiceExecutable_,{"--operation","sd2-format","--token",sd2Token_},{},600,true))handleSd2Reply({});
        }
        return true;
    }
    if(utility_==Utility::ForeignStorage){
        if(request==Request::UtilityBack){if(pendingForeignStorage_)declinedForeignCard_=cardId(*pendingForeignStorage_);pendingForeignStorage_.reset();utility_=Utility::None;optionsMenu_.close();}
        else if(request==Request::ConfirmUtility&&pendingForeignStorage_){
            const auto id=cardId(*pendingForeignStorage_);const auto current=GameStorages::discover();
            if(std::none_of(current.begin(),current.end(),[&](const auto& card){return cardId(card)==id&&card.readOnly;})){
                pendingForeignStorage_.reset();utility_=Utility::None;optionsMenu_.close();notify("Game card changed; refresh storage",true);return true;
            }
            try{
                auto candidate=settings_;if(candidate.approvedReadOnlyCards.size()>1000)candidate.approvedReadOnlyCards.clear();
                if(!approved(candidate.approvedReadOnlyCards,id))candidate.approvedReadOnlyCards+=id+' ';
                candidate.save(configDirectory_/"launcher.xml");settings_=std::move(candidate);
            }catch(const std::exception& error){notify(error.what(),true);return true;}
            pendingForeignStorage_.reset();utility_=Utility::None;optionsMenu_.close();storageChosen_=false;refreshSystems(false);
        }
        return true;
    }
    if(utility_!=Utility::BiosSource)return false;
    if(request==Request::UtilityBack){utility_=Utility::None;optionsMenu_.openSettings(settings_.language,12);}
    else if(request==Request::UtilitySelect){
        auto candidate=settings_;const auto selected=optionsMenu_.utilitySelection();
        if(selected<0 || std::size_t(selected)>=biosSourceIds_.size())return true;
        candidate.biosStorage=biosSourceIds_[selected];
        try{candidate.save(configDirectory_/"launcher.xml");settings_=std::move(candidate);refreshSystems(false);openBiosSource();}
        catch(const std::exception& error){notify(error.what(),true);}
    }
    return true;
}

void Application::startSd2Probe(bool automatic){
    if(!canPrepareSd2()){sd2StartupPending_=false;return;}
    if(scrapeJob_.running()||serviceJob_.running()){notify("Wait for the current operation to finish",true);return;}
    sd2Automatic_=automatic;serviceOperation_="sd2-probe";utility_=Utility::Sd2Probe;
    optionsMenu_.openUtility(tr("SD2"),{tr("Inspecting the second card...")},false);
    if(!serviceJob_.start(systemServiceExecutable_,{"--operation","sd2-probe"},{},90,true))handleSd2Reply({});
}
void Application::handleSd2Reply(pugi::xml_node root){
    const bool okay=serviceJob_.succeeded()&&!*root.attribute("error").value();
    if(serviceOperation_=="sd2-mount"){
        if(okay&&root.attribute("mounted").as_bool()){
            const auto cid=sd2Token_.substr(0,32);auto candidate=settings_;
            if(candidate.approvedReadOnlyCards.size()>1000)candidate.approvedReadOnlyCards.clear();
            if(!approved(candidate.approvedReadOnlyCards,cid))candidate.approvedReadOnlyCards+=cid+' ';
            try{candidate.save(configDirectory_/"launcher.xml");settings_=std::move(candidate);}
            catch(const std::exception& error){notify(error.what(),true);}
            utility_=Utility::None;optionsMenu_.close();storageChosen_=false;refreshSystems(false);
        }else{utility_=Utility::Sd2Result;optionsMenu_.openUtilityText(tr("SD2 UNAVAILABLE"),tr(*root.attribute("error").value()?root.attribute("error").value():"Cannot mount SD2 read-only"));}
        return;
    }
    if(serviceOperation_=="sd2-format"){
        sd2Formatting_=false;sd2Token_.clear();utility_=Utility::Sd2Result;
        if(okay&&root.attribute("prepared").as_bool()){
            refreshSystems(false);utility_=Utility::Sd2Result;
            optionsMenu_.openUtilityText(tr("SD2 READY"),tr("SD2 is prepared. Copy games into its system folders, then refresh Systems. Existing SD1 data were kept."));
        }else optionsMenu_.openUtilityText(tr("SD2 PREPARATION FAILED"),tr(*root.attribute("error").value()?root.attribute("error").value():"Storage service unavailable"));
        return;
    }
    const std::string status=root.attribute("status").value();sd2Device_=root.attribute("device").value();sd2Token_=root.attribute("token").value();sd2CanFormat_=root.attribute("canFormat").as_bool();
    std::ostringstream size;size<<std::fixed<<std::setprecision(1)<<root.attribute("bytes").as_ullong()/1073741824.0<<" GiB";sd2Size_=size.str();
    sd2Partitions_.clear();for(auto volume:root.children("partition")){
        std::ostringstream label;label<<volume.attribute("device").value()<<" · "<<volume.attribute("label").value()<<" · "<<volume.attribute("type").value()<<" · "<<std::fixed<<std::setprecision(1)<<volume.attribute("bytes").as_ullong()/1073741824.0<<" GiB";
        sd2Partitions_.emplace_back(volume.attribute("number").value(),label.str());
    }
    const std::string distro=root.attribute("distro").value();if(!distro.empty()&&distro!="Unknown")sd2Distro_=distro;
    if(sd2Automatic_&&status!="blank"){
        const bool visible=pendingForeignStorage_||std::any_of(gameStorages_.begin(),gameStorages_.end(),[](const auto& card){return card.id=="sd2";});
        if(!visible&&status=="compatible"&&root.attribute("canMount").as_bool()){showSd2Partitions();return;}
        if(!visible&&!sd2Device_.empty()&&(status=="unknown"||status=="unsupported"||status=="compatible"||status=="busy")){
            utility_=Utility::Sd2Result;optionsMenu_.openUtilityText(tr("SD2 UNAVAILABLE"),tr("The card could not be mounted safely. No formatting or repair was performed. Check its filesystem and game partition."));return;
        }
        utility_=Utility::None;optionsMenu_.close();return;
    }
    if(okay&&!sd2Automatic_&&status=="compatible"&&root.attribute("canMount").as_bool()){
        utility_=Utility::Sd2Actions;std::vector<std::string> rows{tr("Use read-only")};if(sd2CanFormat_)rows.push_back(tr("Erase and prepare SD2"));
        optionsMenu_.openUtility(tr("SD2"),std::move(rows));return;
    }
    if(!okay||!sd2CanFormat_){
        utility_=Utility::Sd2Result;optionsMenu_.openUtilityText(tr("SD2"),tr(!okay?(*root.attribute("error").value()?root.attribute("error").value():"Storage service unavailable"):status=="none"?"No second SD card detected":"SD2 is in use or unavailable for preparation"));return;
    }
    utility_=Utility::Sd2Confirm;
    optionsMenu_.openUtilityQuestion(tr(status=="blank"?"UNFORMATTED SD2":"PREPARE SD2"),sd2Device_+" · "+sd2Size_+"\n\n"+
        tr("Create one exFAT games partition and the RetroRun folders? This erases every partition and all data on SD2. SD1 will not be changed."),tr("Continue"),8);optionsMenu_.setUtilityFullScreen();
}
void Application::confirmSd2Erase(){
    utility_=Utility::Sd2Erase;
    optionsMenu_.openUtilityQuestion(tr("ERASE ALL SD2 DATA?"),sd2Device_+" · "+sd2Size_+"\n\n"+
        tr("All existing SD2 partitions and files will be permanently erased. Continue only if this is the card you want to prepare."),tr("Erase and prepare SD2"),8);optionsMenu_.setUtilityFullScreen();
}

void Application::showSd2Partitions(){
    utility_=Utility::Sd2Partitions;std::vector<std::string> rows;
    for(const auto& partition:sd2Partitions_)rows.push_back(partition.second);
    if(rows.empty()){utility_=Utility::Sd2Result;optionsMenu_.openUtilityText(tr("SD2"),tr("No supported game partition was found."));return;}
    optionsMenu_.openUtility(tr("SELECT SD2 GAME PARTITION"),std::move(rows));optionsMenu_.setUtilityFullScreen();
}
