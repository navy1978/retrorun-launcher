#include "Application.h"
#include "i18n/Messages.h"
#include <algorithm>
#include <pugixml.hpp>

void Application::showAchievementSetup(bool expired){
    badgeDue_=0;serviceJob_.stop();utility_=Utility::AchievementsPrompt;
    optionsMenu_.openUtilityQuestion(tr("RETROACHIEVEMENTS"),tr(expired?
        "Your RetroAchievements session has expired. Would you like to sign in again?":
        "RetroAchievements is not configured. Would you like to configure your account?"),tr("Configure"));
}
void Application::returnToAchievementActivity(bool load){
    achievementReturnToActivity_=false;achievementActivityPending_=false;
    if(navigation_.section()==Navigation::Section::Tools){navigation_.select(Navigation::Section::Activity);shellView_.resetSelection();enterActivity();}
    activityPage_=ActivityPage::Collections;activityMenu_.selectSystem("auto-retroachievements");
    utility_=Utility::None;optionsMenu_.close();if(load)loadAchievementGames();persistSelection();redraw_=true;
}
void Application::loadAchievementGames(bool refresh,unsigned offset){
    badgeDue_=0;serviceJob_.stop();utility_=Utility::Achievements;achievementOffset_=offset;
    if(!achievementConfigured_){
        showAchievementSetup();return;
    }
    serviceOperation_="achievements-games";
    optionsMenu_.openUtility(tr("RETROACHIEVEMENTS"),{tr("Loading achievement progress...")},false);
    std::vector<std::string> args{"--operation",serviceOperation_,"--config",achievementConfig_.string(),"--cache",(LibraryCache::defaultDirectory()/"retroachievements").string(),"--offset",std::to_string(offset)};
    if(refresh)args.insert(args.end(),{"--refresh","true"});
    if(!serviceJob_.start(systemServiceExecutable_,std::move(args),{},60))optionsMenu_.openUtility(tr("RETROACHIEVEMENTS"),{tr(serviceJob_.error().c_str())},false);
}
void Application::loadAchievementTrophies(bool refresh){
    if(selectedAchievementGame_>=achievementGames_.size())return;
    serviceJob_.stop();badgeDue_=0;previewTrophy_=-1;utility_=Utility::AchievementTrophies;serviceOperation_="achievements-trophies";
    optionsMenu_.openUtility(achievementGames_[selectedAchievementGame_].title,{tr("Loading achievements...")},false);
    std::vector<std::string> args{"--operation",serviceOperation_,"--config",achievementConfig_.string(),"--cache",(LibraryCache::defaultDirectory()/"retroachievements").string(),"--game",std::to_string(achievementGames_[selectedAchievementGame_].id)};
    if(refresh)args.insert(args.end(),{"--refresh","true"});
    if(!serviceJob_.start(systemServiceExecutable_,std::move(args),{},60))optionsMenu_.openUtility(tr("RETROACHIEVEMENTS"),{tr(serviceJob_.error().c_str())},false);
}
void Application::showAchievementGames(){
    utility_=Utility::Achievements;std::vector<std::string> rows,values;std::vector<bool> active;
    for(const auto& game:achievementGames_){rows.push_back(game.title+(game.system.empty()?"":" · "+game.system));values.push_back(std::to_string(game.earned)+" / "+std::to_string(game.total));active.push_back(game.earned>0);}
    if(achievementMore_){rows.push_back(tr("Load more systems"));values.emplace_back();active.push_back(false);}
    if(rows.empty())rows.push_back(tr("No unlocked achievements in these systems"));
    optionsMenu_.openUtility(tr("RETROACHIEVEMENTS"),std::move(rows),!achievementGames_.empty() || achievementMore_);
    optionsMenu_.setUtilityValues(std::move(values),std::move(active));optionsMenu_.setUtilitySelection(selectedAchievementGame_);
}
void Application::showAchievementTrophies(){
    utility_=Utility::AchievementTrophies;std::vector<std::string> rows,values;std::vector<bool> active;
    for(const auto& trophy:earnedTrophies_){rows.push_back(trophy.title);values.push_back(std::to_string(trophy.points)+(trophy.hardcore?" H":""));active.push_back(trophy.unlocked);}
    if(rows.empty())rows.push_back(tr("No achievements available"));
    const auto title=selectedAchievementGame_<achievementGames_.size()?achievementGames_[selectedAchievementGame_].title:tr("RETROACHIEVEMENTS");
    optionsMenu_.openUtility(title,std::move(rows),!earnedTrophies_.empty());optionsMenu_.setUtilityValues(std::move(values),std::move(active));
    previewTrophy_=-1;selectAchievementPreview();
}
void Application::selectAchievementPreview(){
    const int index=optionsMenu_.utilitySelection();if(index==previewTrophy_)return;
    if(serviceOperation_=="achievements-badge")serviceJob_.stop();badgeDue_=0;previewTrophy_=index;
    if(index<0 || std::size_t(index)>=earnedTrophies_.size()){optionsMenu_.setUtilityPreview({},tr("No achievements available"),false);return;}
    const auto& trophy=earnedTrophies_[index];
    optionsMenu_.setUtilityPreview(trophy.preview,tr(trophy.hardcore?"Unlocked · Hardcore":trophy.unlocked?"Unlocked":"Locked"),!trophy.preview.empty());
    optionsMenu_.setUtilityPreviewDetails(trophy.title,trophy.description);
    if(trophy.preview.empty() && !trophy.badge.empty())badgeDue_=SDL_GetTicks()+200;
}
void Application::updateAchievementActivity(Uint32 now){
    if(!badgeDue_ || !SDL_TICKS_PASSED(now,badgeDue_) || displaySleeping_)return;
    badgeDue_=0;if(utility_!=Utility::AchievementTrophies || !optionsMenu_.isOpen() || previewTrophy_<0 || std::size_t(previewTrophy_)>=earnedTrophies_.size())return;
    serviceJob_.stop();serviceOperation_="achievements-badge";
    serviceJob_.start(systemServiceExecutable_,{"--operation",serviceOperation_,"--config",achievementConfig_.string(),"--cache",(LibraryCache::defaultDirectory()/"retroachievements").string(),"--badge",earnedTrophies_[previewTrophy_].badge},{},30);
}
void Application::handleAchievementActivity(pugi::xml_node root){
    if(root.attribute("offline").as_bool())notify("Showing cached achievements");
    if(serviceOperation_=="achievements-games"){
        if(!achievementOffset_)achievementGames_.clear();
        for(auto node:root.children("game")){
            if(achievementGames_.size()>=10000)break;
            const auto id=node.attribute("id").as_uint();if(std::any_of(achievementGames_.begin(),achievementGames_.end(),[&](const AchievementGame& game){return game.id==id;}))continue;
            achievementGames_.push_back({id,node.attribute("total").as_uint(),node.attribute("earned").as_uint(),node.attribute("hardcore").as_uint(),node.attribute("title").value(),node.attribute("system").value()});
        }
        achievementNext_=root.attribute("next").as_uint();
        achievementMore_=root.attribute("more").as_bool() && achievementNext_>achievementOffset_ && achievementGames_.size()<10000;showAchievementGames();
    }else if(serviceOperation_=="achievements-trophies"){
        earnedTrophies_.clear();for(auto node:root.children("trophy")){
            if(earnedTrophies_.size()>=5000)break;
            earnedTrophies_.push_back({node.attribute("id").as_uint(),node.attribute("points").as_uint(),node.attribute("title").value(),node.attribute("description").value(),node.attribute("badge").value(),node.attribute("date").value(),{},node.attribute("hardcore").as_bool(),node.attribute("unlocked").as_bool()});
        }
        showAchievementTrophies();
    }else if(serviceOperation_=="achievements-badge" && previewTrophy_>=0 && std::size_t(previewTrophy_)<earnedTrophies_.size()){
        auto& trophy=earnedTrophies_[previewTrophy_];trophy.preview=root.attribute("preview").value();
        optionsMenu_.setUtilityPreview(trophy.preview,tr(trophy.hardcore?"Unlocked · Hardcore":trophy.unlocked?"Unlocked":"Locked"),!trophy.preview.empty());
        optionsMenu_.setUtilityPreviewDetails(trophy.title,trophy.description);
    }
}
bool Application::handleAchievementAction(OptionsMenu::Request request){
    if(utility_==Utility::AchievementsPrompt){
        if(request==OptionsMenu::Request::UtilityBack){utility_=Utility::None;optionsMenu_.close();return true;}
        if(request==OptionsMenu::Request::ConfirmUtility){
            if(navigation_.section()==Navigation::Section::Activity){navigation_.select(Navigation::Section::Tools);activityPage_=ActivityPage::Collections;activityMenu_.resetSelection();shellView_.resetSelection();}
            achievementReturnToActivity_=true;showAchievementAccount();optionsMenu_.setUtilitySelection(1);return true;
        }
        return true;
    }
    if(utility_!=Utility::Achievements && utility_!=Utility::AchievementTrophies)return false;
    if(request==OptionsMenu::Request::UtilityBack){
        serviceJob_.stop();badgeDue_=0;
        if(utility_==Utility::AchievementTrophies)showAchievementGames();else{utility_=Utility::None;optionsMenu_.close();}
        return true;
    }
    if(request!=OptionsMenu::Request::UtilitySelect)return false;
    if(utility_==Utility::AchievementTrophies)return true;
    if(!achievementConfigured_){showAchievementSetup();return true;}
    const auto selected=static_cast<unsigned>(optionsMenu_.utilitySelection());
    if(selected<achievementGames_.size()){selectedAchievementGame_=selected;loadAchievementTrophies();}
    else if(achievementMore_){selectedAchievementGame_=achievementGames_.size();loadAchievementGames(false,achievementNext_);}
    return true;
}
