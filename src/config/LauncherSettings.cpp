#include "LauncherSettings.h"
#include "app/Navigation.h"
#include "model/LanguageOptions.h"
#include <algorithm>
#include <pugixml.hpp>
#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <fcntl.h>
#include <sstream>
#include <stdexcept>
#include <string>
#include <unistd.h>

namespace {
bool read(pugi::xml_document& document, const std::filesystem::path& path)
{
    if (!std::filesystem::exists(path)) return false;
    if (std::filesystem::file_size(path)>65536 || !document.load_file(path.c_str()) ||
        !document.child("launcher")) throw std::runtime_error("Invalid launcher settings XML");
    return true;
}
}

LauncherSettings LauncherSettings::load(const std::filesystem::path& path, bool defaultAnimations)
{
    LauncherSettings settings{defaultAnimations};
    pugi::xml_document document;
    if (read(document,path)) {
        const std::string language=document.child("launcher").child("language").child_value();
        if (std::any_of(launcherLanguages.begin(),launcherLanguages.end(),[&](const LauncherLanguage& value){
            return language==value.id;
        })) settings.language=language;
        const auto root=document.child("launcher");
        const std::string approvals=root.child_value("approvedReadOnlyCards");
        if(approvals.size()<=1088&&approvals.find_first_not_of("0123456789abcdefABCDEF ")==std::string::npos)settings.approvedReadOnlyCards=approvals;
        const std::string card=root.child_value("gameStorage"),bios=root.child_value("biosStorage");
        if(card=="sd1"||card=="sd2")settings.gameStorage=card;
        if(bios=="sd1"||bios=="sd2"||bios=="auto")settings.biosStorage=bios;
        const std::string selectedTheme=document.child("launcher").child("nativeTheme").child_value();
        if(validNativeThemeId(selectedTheme))settings.nativeTheme=selectedTheme;
        if(const auto node=root.child("highContrast")){
            const std::string value=node.child_value();
            if(value!="true" && value!="false" && value!="1" && value!="0")throw std::runtime_error("Invalid highContrast setting");
            settings.setHighContrast(value=="true" || value=="1");
        }
        if(selectedTheme=="high-contrast"){settings.nativeTheme="default-high-contrast";}
        else if(selectedTheme=="art-book-water-native")settings.setNativeTheme("default");
        const auto value=document.child("launcher").child("systemAnimations");
        if (value) {
            const std::string text=value.child_value();
            if (text=="true" || text=="1") settings.systemAnimations=true;
            else if (text=="false" || text=="0") settings.systemAnimations=false;
            else throw std::runtime_error("Invalid systemAnimations setting");
        }
        if(const auto node=root.child("uiAnimations")) {
            const std::string value=node.child_value();
            if(value!="true" && value!="false" && value!="1" && value!="0")throw std::runtime_error("Invalid uiAnimations setting");
            settings.uiAnimations=value=="true" || value=="1";
        }
        if(const auto node=root.child("animationLevel")){
            const auto found=std::find(animationLevelNames.begin(),animationLevelNames.end(),node.child_value());
            if(found==animationLevelNames.end())throw std::runtime_error("Invalid animation level");
            settings.animationLevel=static_cast<AnimationLevel>(found-animationLevelNames.begin());
        }else if(root.child("systemAnimations") && root.child("uiAnimations") && !settings.systemAnimations && !settings.uiAnimations)
            settings.animationLevel=AnimationLevel::Off; // Preserve explicitly disabled legacy installations.
        settings.screenScraperCovers=root.child("screenScraperCovers").text().as_bool(false);
        if(const auto node=root.child("manualsOnline")) {
            const std::string value=node.child_value();
            if(value!="true" && value!="false" && value!="1" && value!="0")throw std::runtime_error("Invalid manualsOnline setting");
            settings.manualsOnline=value=="true" || value=="1";
        }
        const auto manualLanguage=[](const std::string& value){return value.empty() || (value.size()==2 && value.find_first_not_of("abcdefghijklmnopqrstuvwxyz")==std::string::npos);};
        settings.manualsPreferredLanguage=root.child_value("manualsPreferredLanguage");
        if(const auto language=root.child("manualsFallbackLanguage"))settings.manualsFallbackLanguage=language.child_value();
        if(!manualLanguage(settings.manualsPreferredLanguage) || !manualLanguage(settings.manualsFallbackLanguage))throw std::runtime_error("Invalid manual language");
        settings.archiveNoticeVersion=root.child("archiveNoticeVersion").text().as_uint(0);
        settings.manualsLegalNoticeVersion=root.child("manualsLegalNoticeVersion").text().as_uint(0);
        if(const auto node=root.child("clock24Hour")) {
            const std::string value=node.child_value();
            if(value!="true" && value!="false" && value!="1" && value!="0")throw std::runtime_error("Invalid clock24Hour setting");
            settings.clock24Hour=value=="true" || value=="1";
        }
        if(const auto node=root.child("dateFormat")) {
            const auto found=std::find(dateFormatNames.begin(),dateFormatNames.end(),node.child_value());
            if(found==dateFormatNames.end())throw std::runtime_error("Invalid date format");
            settings.dateFormat=static_cast<DateFormat>(found-dateFormatNames.begin());
        }
        if (const auto node=root.child("notificationVibration")) {
            const std::string value=node.child_value();
            if (value!="true" && value!="false" && value!="1" && value!="0") throw std::runtime_error("Invalid notificationVibration setting");
            settings.notificationVibration=value=="true" || value=="1";
        }
        if (const auto node=root.child("swapMenuAB"))
            settings.swapMenuAB=node.text().as_bool(false);
        if (const auto node=root.child("uiSounds")) {
            const std::string value=node.child_value();
            if (value!="true" && value!="false" && value!="1" && value!="0") throw std::runtime_error("Invalid uiSounds setting");
            settings.uiSounds=value=="true" || value=="1";
        }
        if(const auto node=root.child("backgroundMusic"))settings.backgroundMusic=node.text().as_bool(true);
        if(const auto node=root.child("musicVolume"))settings.musicVolume=std::clamp(node.text().as_int(90),0,100);
        if(const auto node=root.child("effectsVolume"))settings.effectsVolume=std::clamp(node.text().as_int(LauncherSettings::defaultEffectsVolume),0,100);
        if(const auto node=root.child("preferUserMusic"))settings.preferUserMusic=node.text().as_bool(true);
        if(const auto node=root.child("explorationMusic"))settings.explorationMusic=node.text().as_bool(false);
        for(auto node:root.child("themeTracks").children("track")){
            const std::string theme=node.attribute("theme").value(),id=node.attribute("id").value();
            if(settings.themeTracks.size()<64 && validNativeThemeId(theme) && validNativeThemeId(id))
                settings.themeTracks.emplace(theme,id);
        }
        settings.hiddenTabs=Navigation::validHiddenTabs(root.child("hiddenTabs").text().as_uint());
        if(const auto node=root.child("systemNames")){
            const std::string value=node.child_value();
            if(value!="true" && value!="false" && value!="1" && value!="0")throw std::runtime_error("Invalid systemNames setting");
            settings.systemNames=value=="true" || value=="1";
        }
        if (const auto node=root.child("backgroundGradient"))settings.backgroundGradient=node.text().as_bool(true);
        if (const auto node=root.child("navigationHints"))settings.navigationHints=node.text().as_bool(true);
        if (const auto node=root.child("showMetadata")) {
            const std::string value=node.child_value();
            if (value!="true" && value!="false" && value!="1" && value!="0") throw std::runtime_error("Invalid showMetadata setting");
            settings.showMetadata=value=="true" || value=="1";
        }
        if (const auto node=root.child("coverStyle")) {
            const auto found=std::find(coverStyleNames.begin(),coverStyleNames.end(),node.child_value());
            if(found==coverStyleNames.end()) throw std::runtime_error("Invalid coverStyle setting");
            settings.coverStyle=static_cast<CoverStyle>(found-coverStyleNames.begin());
        }
        if (const auto node=root.child("systemTransition")) {
            const auto found=std::find(systemTransitionNames.begin(),systemTransitionNames.end(),node.child_value());
            if (found==systemTransitionNames.end()) throw std::runtime_error("Invalid systemTransition setting");
            settings.systemTransition=static_cast<SystemTransition>(found-systemTransitionNames.begin());
        }
        if (const auto node=root.child("sleepMinutes")) {
            const std::string text=node.child_value();
            const auto found=std::find_if(displaySleepMinutes.begin(),displaySleepMinutes.end(),[&](unsigned minutes){return text==std::to_string(minutes);});
            if (found==displaySleepMinutes.end()) throw std::runtime_error("Invalid sleepMinutes setting");
            settings.sleepMinutes=*found;
        }
    }
    return settings;
}

std::string LauncherSettings::loadFrontendTheme(const std::filesystem::path& path){
    pugi::xml_document document;if(!read(document,path))return "follow";
    const std::string value=document.child("launcher").child_value("frontendTheme");
    return validFrontendTheme(value)?value:"follow";
}

void LauncherSettings::save(const std::filesystem::path& path) const {save(path,{});}

std::string LauncherSettings::loadScreenEffect(const std::filesystem::path& path){
    pugi::xml_document document;if(!read(document,path))return "off";
    const std::string value=document.child("launcher").child_value("screenEffect");
    return value=="scanlines" || value=="crt"?value:"off";
}

std::string LauncherSettings::loadFontSize(const std::filesystem::path& path){
    pugi::xml_document document;if(!read(document,path))return "normal";
    return std::string(document.child("launcher").child_value("fontSize"))=="bigger"?"bigger":"normal";
}
void LauncherSettings::save(const std::filesystem::path& path,const std::string& frontendTheme,const std::string& screenEffect) const {save(path,frontendTheme,screenEffect,{});}
void LauncherSettings::save(const std::filesystem::path& path,const std::string& frontendTheme,const std::string& screenEffect,const std::string& fontSize) const
{
    if (std::none_of(launcherLanguages.begin(),launcherLanguages.end(),[&](const LauncherLanguage& value){
        return language==value.id;
    })) throw std::runtime_error("Unsupported launcher language");
    if(!validNativeThemeId(nativeThemeId()))throw std::runtime_error("Invalid theme identifier");
    const auto animation=static_cast<unsigned>(animationLevel);
    if(animation>=animationLevelNames.size())throw std::runtime_error("Invalid animation level");
    const auto transition=static_cast<std::size_t>(systemTransition);
    if (transition>=systemTransitionNames.size() ||
        std::find(displaySleepMinutes.begin(),displaySleepMinutes.end(),sleepMinutes)==displaySleepMinutes.end())
        throw std::runtime_error("Invalid theme setting");
    if(static_cast<unsigned>(coverStyle)>=coverStyleNames.size())throw std::runtime_error("Invalid cover style");
    if(static_cast<unsigned>(dateFormat)>=dateFormatNames.size())throw std::runtime_error("Invalid date format");
    pugi::xml_document document;
    if (!read(document,path)) document.append_child("launcher");
    auto root=document.child("launcher");
    auto value=root.child("systemAnimations");
    if (!value) value=root.append_child("systemAnimations");
    value.text().set(systemAnimations);
    const auto manualValue=[&](const char* name,const std::string& text){auto node=root.child(name);if(!node)node=root.append_child(name);node.text().set(text.c_str());};
    manualValue("screenScraperCovers",screenScraperCovers?"true":"false");
    manualValue("manualsOnline",manualsOnline?"true":"false");
    manualValue("manualsPreferredLanguage",manualsPreferredLanguage);
    manualValue("manualsFallbackLanguage",manualsFallbackLanguage);
    manualValue("archiveNoticeVersion",std::to_string(archiveNoticeVersion));
    manualValue("manualsLegalNoticeVersion",std::to_string(manualsLegalNoticeVersion));
    auto artwork=root.child("uiAnimations");if(!artwork)artwork=root.append_child("uiAnimations");artwork.text().set(uiAnimations);
    auto locale=root.child("language");
    if (!locale) locale=root.append_child("language");
    locale.text().set(language.c_str());
    const auto set=[&](const char* key,const char* text) {
        auto node=root.child(key);if (!node) node=root.append_child(key);node.text().set(text);
    };
    set("animationLevel",animationLevelNames[animation].data());
    if(!frontendTheme.empty()){if(!validFrontendTheme(frontendTheme))throw std::runtime_error("Invalid frontend theme");set("frontendTheme",frontendTheme.c_str());}
    if(!screenEffect.empty()){if(screenEffect!="off" && screenEffect!="scanlines" && screenEffect!="crt")throw std::runtime_error("Invalid screen effect");set("screenEffect",screenEffect.c_str());}
    if(!fontSize.empty()){if(fontSize!="normal" && fontSize!="bigger")throw std::runtime_error("Invalid font size");set("fontSize",fontSize.c_str());}
    set("nativeTheme",nativeThemeId().c_str());
    set("highContrast",highContrast()?"true":"false");
    if(gameStorage!="sd1"&&gameStorage!="sd2")throw std::runtime_error("Invalid game storage");
    if(biosStorage!="auto"&&biosStorage!="sd1"&&biosStorage!="sd2")throw std::runtime_error("Invalid BIOS storage");
    set("gameStorage",gameStorage.c_str());set("biosStorage",biosStorage.c_str());
    set("approvedReadOnlyCards",approvedReadOnlyCards.c_str());
    set("clock24Hour",clock24Hour?"true":"false");
    set("dateFormat",dateFormatNames[static_cast<unsigned>(dateFormat)].data());
    set("coverStyle",coverStyleNames[static_cast<unsigned>(coverStyle)].data());
    set("hiddenTabs",std::to_string(Navigation::validHiddenTabs(hiddenTabs)).c_str());
    set("systemNames",systemNames?"true":"false");
    set("showMetadata",showMetadata?"true":"false");
    set("backgroundGradient",backgroundGradient?"true":"false");
    set("navigationHints",navigationHints?"true":"false");
    set("uiSounds",uiSounds?"true":"false");
    set("swapMenuAB",swapMenuAB?"true":"false");
    set("backgroundMusic",backgroundMusic?"true":"false");
    set("musicVolume",std::to_string(musicVolume).c_str());
    set("effectsVolume",std::to_string(effectsVolume).c_str());
    set("preferUserMusic",preferUserMusic?"true":"false");
    set("explorationMusic",explorationMusic?"true":"false");
    root.remove_child("themeTracks");
    if(!themeTracks.empty()){
        auto tracks=root.append_child("themeTracks");
        for(const auto& [theme,id]:themeTracks){
            auto node=tracks.append_child("track");
            node.append_attribute("theme")=theme.c_str();
            node.append_attribute("id")=id.c_str();
        }
    }
    set("notificationVibration",notificationVibration?"true":"false");
    set("systemTransition",systemTransitionNames[transition].data());
    set("sleepMinutes",std::to_string(sleepMinutes).c_str());
    std::ostringstream output;document.save(output,"  ");
    const auto bytes=output.str();
    if (!path.parent_path().empty()) std::filesystem::create_directories(path.parent_path());
    std::string name=path.string()+".XXXXXX";
    const int fd=mkstemp(name.data());
    if (fd<0) throw std::runtime_error("Cannot create launcher settings file");
    struct Temporary {
        int fd; const std::string& name;
        ~Temporary() { if (fd>=0) close(fd); unlink(name.c_str()); }
    } temporary{fd,name};
    std::size_t offset=0;
    while (offset<bytes.size()) {
        const auto count=write(fd,bytes.data()+offset,bytes.size()-offset);
        if (count<0 && errno==EINTR) continue;
        if (count<=0) throw std::runtime_error("Cannot write launcher settings");
        offset+=static_cast<std::size_t>(count);
    }
    if (fsync(fd)!=0) throw std::runtime_error("Cannot sync launcher settings");
    const int closed=close(fd);temporary.fd=-1;
    if (closed!=0 || rename(name.c_str(),path.c_str())!=0)
        throw std::runtime_error("Cannot replace launcher settings");
}
