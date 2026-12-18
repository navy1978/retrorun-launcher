#include "Application.h"
#include "ui/UiViewport.h"
#include <cstdlib>
#include "ui/ThemeAssets.h"
#include "ui/SelectionLight.h"
#include "i18n/Messages.h"

void Application::applyNativeTheme(const NativeTheme& source){
    // Keep a raw copy so resize, contrast and FE changes never scale twice.
    const auto raw=&source==&nativeTheme_?themeSource_:source;themeSource_=raw;
    auto theme=withHighContrast(raw,settings_.highContrast());
    int width=640,height=480;if(renderer_)getUiViewportSize(renderer_,&width,&height);
    typographyWidth_=width;typographyHeight_=height;
    theme.metrics=responsiveThemeMetrics(raw.metrics,width,height,fontSize_=="bigger");
    vintage::worker().invalidate();
    const bool fontChange=!sameThemeFonts(activeThemeMetrics(),theme.metrics) || !theme.metrics.font.empty() || !activeThemeMetrics().font.empty();
    const bool changedSoundtrack=nativeTheme_.id!=theme.id;
    nativeTheme_=theme;refreshThemeTrackName();
    if(changedSoundtrack){backgroundMusic_.stop();musicRequested_=MusicMode::Off;}
    activeThemeMetrics()=theme.metrics;applyNavigationHints();
    optionsMenu_.setFontSize(fontSize_);
    // La luce che scorre sulla riga selezionata e le animazioni sull'artwork
    // prendono il colore del testo: bianche sui temi scuri, verde scuro sul
    // Game Boy chiaro, dove il focus verde acceso non si legge.
    SelectionLight::setColor(theme.colors.text);
    // Inherited by the core manager/session and FE. Config files remain intact.
    if(::setenv("RETRORUN_OSD_THEME",frontendOsdTheme(frontendTheme_=="follow"?theme.id:frontendTheme_),1)!=0)
        throw std::runtime_error("Cannot select frontend theme");
    configureThemeAssets({theme.directory,defaultThemeDirectory()},theme.assets,theme.neon);
    if(fontChange){
        systemList_.reloadThemeFonts();gameList_.reloadThemeFonts();favoriteList_.reloadThemeFonts();
        activityList_.reloadThemeFonts();if(freeGamesInitialized_)freeGamesList_.reloadThemeFonts();if(demoSceneInitialized_)demoSceneList_.reloadThemeFonts();if(portsInitialized_)portsList_.reloadThemeFonts();activityMenu_.reloadThemeFonts();shellView_.reloadThemeFonts();
        screenshots_.reloadThemeFonts();optionsMenu_.shutdown();infoMenu_.shutdown();logMenu_.shutdown();
        textEntry_.reloadThemeFonts();volumeOverlay_.shutdown();
    }
    systemList_.clearTextures();systemList_.configureConsoleArtwork(defaultThemeDirectory());
    activityMenu_.clearTextures();activityMenu_.configureConsoleArtwork(defaultThemeDirectory(),"activity");
    shellView_.refreshThemeAssets();
    const auto& colors=theme.colors;
    systemList_.setThemeColors(colors);gameList_.setThemeColors(colors);
    favoriteList_.setThemeColors(colors);freeGamesList_.setThemeColors(colors);demoSceneList_.setThemeColors(colors);portsList_.setThemeColors(colors);activityList_.setThemeColors(colors);activityMenu_.setThemeColors(colors);
    shellView_.setThemeColors(colors);optionsMenu_.setThemeColors(colors);infoMenu_.setThemeColors(colors);
    logMenu_.setThemeColors(colors);textEntry_.setThemeColors(colors);volumeOverlay_.setThemeColors(colors);
    screenshots_.setThemeColors(colors);gameTransition_.setThemeColors(colors);tabTransition_.setThemeColors(colors);
    optionsMenu_.setNativeThemeName(theme.name);optionsMenu_.setHighContrast(settings_.highContrast());
    std::array<std::vector<std::filesystem::path>,6> clips;
    const char* names[]={"navigation-select-tick.wav","button-beep-tap.wav","navigation-menu-select.wav","artwork-glitch.wav","artwork-scan.wav","artwork-detail.wav"};
    for(unsigned i=0;i<clips.size();++i){
        const auto logical=std::string("sounds/")+names[i];
        if(theme.inheritSounds)clips[i]=themeAssetCandidates(logical,defaultThemeDirectory()/logical);
        else{
            if(const auto asset=theme.assets.find(logical);asset!=theme.assets.end())clips[i].push_back(asset->second);
            if(!theme.directory.empty())clips[i].push_back(theme.directory/logical);
        }
    }
    uiSounds_.setThemeSources(std::move(clips));
    const auto cue=[this](ArtworkAnimator::Cue effect){
        playUiSound(effect==ArtworkAnimator::Cue::Scan?UiSounds::Cue::ArtworkScan:
            effect==ArtworkAnimator::Cue::Glitch?UiSounds::Cue::ArtworkGlitch:UiSounds::Cue::ArtworkDetail);
    };
    const auto canStart=[this]{
        constexpr Uint32 minimumIntervalMs=10000;
        const auto now=SDL_GetTicks();
        if(lastArtworkEffect_ && now-*lastArtworkEffect_<minimumIntervalMs)return false;
        lastArtworkEffect_=now;
        return true;
    };
    systemList_.setArtworkStartGate(canStart);
    activityMenu_.setArtworkStartGate(canStart);
    shellView_.setArtworkStartGate(canStart);
    systemList_.setArtworkCue(cue);activityMenu_.setArtworkCue(cue);shellView_.setArtworkCue(cue);
    redraw_=true;
}
std::size_t Application::selectedThemeTrack() const {
    const auto saved=settings_.themeTracks.find(nativeTheme_.id);
    const std::string id=saved!=settings_.themeTracks.end()?saved->second:
        (settings_.explorationMusic?"exploration-theme":"save-space");
    const auto& tracks=nativeTheme_.tracks;
    const auto match=std::find_if(tracks.begin(),tracks.end(),[&](const auto& track){return track.id==id;});
    return match==tracks.end()?0:match-tracks.begin();
}
void Application::refreshThemeTrackName(){
    const auto& tracks=nativeTheme_.tracks;
    optionsMenu_.setThemeTrackName(tr(tracks.empty()?"None":tracks[selectedThemeTrack()].label.c_str()));
}
void Application::applyNavigationHints(){
    ControlHints::height=settings_.navigationHints?std::max(42,activeThemeMetrics().footer*3+12):0;
    optionsMenu_.setBackgroundGradient(settings_.backgroundGradient);
    optionsMenu_.setNavigationHints(settings_.navigationHints);
}
void Application::openThemeTracks(){
    std::vector<std::string> labels;
    for(const auto& track:nativeTheme_.tracks)labels.push_back(tr(track.label.c_str()));
    if(labels.empty()){notify("No tracks in this theme");return;}
    const auto active=selectedThemeTrack();
    utility_=Utility::ThemeTracks;optionsMenu_.openUtility(tr("Theme track"),std::move(labels));
    optionsMenu_.setUtilityActive(active);optionsMenu_.setUtilitySelection(active);
}
void Application::openNativeThemes(){
    nativeThemes_=NativeThemeRepository(defaultThemeDirectory().parent_path(),configDirectory_/"themes").list();
    std::sort(nativeThemes_.begin(),nativeThemes_.end(),[](const auto& a,const auto& b){return std::string(tr(a.name.c_str()))<std::string(tr(b.name.c_str()));});
    std::vector<std::string> labels;int applied=0;
    for(std::size_t i=0;i<nativeThemes_.size();++i){labels.push_back(tr(nativeThemes_[i].name.c_str()));if(nativeThemes_[i].id==settings_.nativeThemeId())applied=static_cast<int>(i);}
    utility_=Utility::NativeThemes;optionsMenu_.openUtility(tr("NATIVE THEME"),std::move(labels));
    std::vector<ThemeColors> previews;
    for(const auto& theme:nativeThemes_)previews.push_back(withHighContrast(theme,settings_.highContrast()).colors);
    optionsMenu_.setUtilityThemePreviews(std::move(previews));
    optionsMenu_.setUtilityActive(applied);optionsMenu_.setUtilitySelection(applied);
}
void Application::openFrontendSettings(){
    utility_=Utility::FrontendSettings;runtimeSettings_.clear();
    std::vector<std::string> rows{tr("Theme")},values;
    std::string themeName=tr("Same as launcher");
    if(frontendTheme_!="follow")for(const auto& theme:NativeThemeRepository(defaultThemeDirectory().parent_path(),configDirectory_/"themes").list())if(theme.id==frontendTheme_)themeName=tr(theme.name.c_str());
    values.push_back(themeName);
    std::vector<std::string> descriptions{tr("Choose the in-game menu theme independently of the launcher.")};
    try{
        const CoreServiceClient service(coreServiceExecutable_,systemsConfigPath_,configDirectory_/"retrorun-profiles.xml");
        for(auto& setting:service.query("list-global","").settings){
            rows.push_back(tr(setting.label.c_str()));values.push_back(tr(setting.display.c_str()));
            descriptions.push_back(tr(setting.description.c_str()));runtimeSettings_.push_back(std::move(setting));
        }
    }catch(const std::exception& error){notify(error.what(),true);}
    optionsMenu_.openUtility(tr("RETRORUN FE"),std::move(rows));optionsMenu_.setUtilityValues(std::move(values),{});
    optionsMenu_.setUtilityDescriptions(std::move(descriptions));
}
void Application::openFrontendThemes(bool standalone){
    frontendThemeStandalone_=standalone;utility_=Utility::FrontendThemes;
    nativeThemes_=NativeThemeRepository(defaultThemeDirectory().parent_path(),configDirectory_/"themes").list();
    nativeThemes_.erase(std::remove_if(nativeThemes_.begin(),nativeThemes_.end(),[](const auto& theme){return !validFrontendTheme(theme.id);}),nativeThemes_.end());
    std::sort(nativeThemes_.begin(),nativeThemes_.end(),[](const auto& a,const auto& b){return std::string(tr(a.name.c_str()))<std::string(tr(b.name.c_str()));});
    std::vector<std::string> rows;std::vector<ThemeColors> previews;int active=-1;
    if(standalone){rows.push_back(tr("Same as launcher"));previews.push_back(nativeTheme_.colors);if(frontendTheme_=="follow")active=0;}
    for(const auto& theme:nativeThemes_){if(theme.id==frontendTheme_)active=static_cast<int>(rows.size());rows.push_back(tr(theme.name.c_str()));previews.push_back(theme.colors);}
    optionsMenu_.openUtility(tr("RETRORUN FE THEME"),std::move(rows));optionsMenu_.setUtilityThemePreviews(std::move(previews));optionsMenu_.setUtilityActive(active);optionsMenu_.setUtilitySelection(std::max(0,active));
}
void Application::applyThemeSelection(const std::string& frontend){
    auto candidate=settings_;candidate.setNativeTheme(pendingNativeTheme_);
    // Validate before persistence; both choices are committed in one atomic XML replacement.
    const auto theme=NativeThemeRepository(defaultThemeDirectory().parent_path(),configDirectory_/"themes").load(candidate.nativeTheme);
    candidate.save(configDirectory_/"launcher.xml",frontend);settings_=std::move(candidate);frontendTheme_=frontend;
    applyNativeTheme(theme);pendingNativeTheme_.clear();openNativeThemes();notify("Theme applied");
}
bool Application::handleNativeThemeUtility(OptionsMenu::Request request){
    using R=OptionsMenu::Request;
    const auto selected=static_cast<std::size_t>(optionsMenu_.utilitySelection());
    try{
        if(utility_==Utility::FontSizes){
            if(request==R::UtilityBack){utility_=Utility::None;optionsMenu_.openSettings(settings_.language,16);}
            else if(request==R::UtilitySelect && selected<2){
                const std::string id=selected?"bigger":"normal";settings_.save(configDirectory_/"launcher.xml",{},{},id);fontSize_=id;applyNativeTheme(themeSource_);optionsMenu_.setUtilityActive(selected);notify("Settings saved");
            }return true;
        }
        if(utility_==Utility::ThemeTracks){
            if(request==R::UtilityBack){utility_=Utility::None;optionsMenu_.openSettings(settings_.language,19);}
            else if(request==R::UtilitySelect && selected<nativeTheme_.tracks.size()){
                auto candidate=settings_;
                candidate.themeTracks[nativeTheme_.id]=nativeTheme_.tracks[selected].id;
                applyMusicSettings(candidate);
                optionsMenu_.setUtilityActive(selectedThemeTrack());
            }
            return true;
        }
        if(utility_==Utility::ScreenEffects){
            if(request==R::UtilityBack){utility_=Utility::None;optionsMenu_.openInterface(4);}
            else if(request==R::UtilitySelect && selected<3){
                const char* modes[]={"off","scanlines","crt"};settings_.save(configDirectory_/"launcher.xml",{},modes[selected]);screenEffect_=modes[selected];optionsMenu_.setScreenEffect(screenEffect_);optionsMenu_.setUtilityActive(selected);notify("Settings saved");
            }return true;
        }
        if(utility_==Utility::FrontendSettings){
            if(request==R::UtilityBack){utility_=Utility::None;optionsMenu_.openSettings(settings_.language,14);}
            else if(request==R::UtilitySelect){
                if(selected==0)openFrontendThemes(true);
                else if(selected-1<runtimeSettings_.size()){
                    const auto& setting=runtimeSettings_[selected-1];frontendSettingKey_=setting.key;runtimeChoices_=setting.choices;
                    std::vector<std::string> rows;int active=0;for(const auto& choice:runtimeChoices_){if(choice.active)active=rows.size();rows.push_back(tr(choice.label.c_str()));}
                    utility_=Utility::FrontendSetting;optionsMenu_.openUtility(tr(setting.label.c_str()),std::move(rows));optionsMenu_.setUtilityActive(active);optionsMenu_.setUtilitySelection(active);optionsMenu_.setUtilityHelp(tr(setting.description.c_str()));
                }
            }return true;
        }
        if(utility_==Utility::FrontendSetting){
            if(request==R::UtilityBack)openFrontendSettings();
            else if(request==R::UtilitySelect && selected<runtimeChoices_.size()){
                const CoreServiceClient service(coreServiceExecutable_,systemsConfigPath_,configDirectory_/"retrorun-profiles.xml");
                service.query("set-global","",{},{},frontendSettingKey_,runtimeChoices_[selected].value);openFrontendSettings();notify("RetroRun settings saved");
            }return true;
        }
        if(utility_==Utility::FrontendThemes){
            if(request==R::UtilityBack){if(frontendThemeStandalone_)openFrontendSettings();else openNativeThemes();}
            else if(request==R::UtilitySelect){
                if(frontendThemeStandalone_){
                    const auto id=selected==0?std::string("follow"):nativeThemes_.at(selected-1).id;
                    settings_.save(configDirectory_/"launcher.xml",id);frontendTheme_=id;applyNativeTheme(nativeTheme_);openFrontendSettings();notify("Theme applied");
                }else applyThemeSelection(nativeThemes_.at(selected).id);
            }return true;
        }
        if(utility_==Utility::NativeThemeConfirm){
            if(request==R::ConfirmUtility)applyThemeSelection("follow");
            // Cancel/back leaves both preferences intact; the second choice is explicit.
            else if(request==R::UtilityBack)openFrontendThemes(false);
            return true;
        }
        if(utility_!=Utility::NativeThemes)return false;
        if(request==R::UtilityBack){pendingNativeTheme_.clear();utility_=Utility::None;optionsMenu_.openSettings(settings_.language,21);return true;}
        if(request!=R::UtilitySelect || selected>=nativeThemes_.size())return true;
        pendingNativeTheme_=nativeThemes_[selected].id;
        utility_=Utility::NativeThemeConfirm;
        optionsMenu_.openUtilityQuestion(tr("APPLY THEME?"),tr("Apply the selected theme? It will also change the RetroRun FE in-game menus. Choose Cancel to select a different theme for RetroRun FE."),tr("Apply to both"),5);
    }catch(const std::exception& error){notify(error.what(),true);}
    return true;
}
