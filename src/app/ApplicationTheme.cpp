#include "Application.h"
#include <cstdlib>
#include "ui/ThemeAssets.h"
#include "ui/SelectionLight.h"
#include "i18n/Messages.h"

void Application::applyNativeTheme(const NativeTheme& source){
    const auto theme=withHighContrast(source,settings_.highContrast());
    vintage::worker().invalidate();
    const bool fontChange=!sameThemeFonts(activeThemeMetrics(),theme.metrics) || !theme.metrics.font.empty() || !activeThemeMetrics().font.empty();
    nativeTheme_=theme;activeThemeMetrics()=theme.metrics;
    // La luce che scorre sulla riga selezionata e le animazioni sull'artwork
    // prendono il colore del testo: bianche sui temi scuri, verde scuro sul
    // Game Boy chiaro, dove il focus verde acceso non si legge.
    SelectionLight::setColor(theme.colors.text);
    // Inherited by the core manager/session and FE. Config files remain intact.
    if(::setenv("RETRORUN_OSD_THEME",frontendOsdTheme(theme.id),1)!=0)
        throw std::runtime_error("Cannot select frontend theme");
    configureThemeAssets({theme.directory,defaultThemeDirectory()},theme.assets,theme.neon);
    if(fontChange){
        systemList_.reloadThemeFonts();gameList_.reloadThemeFonts();favoriteList_.reloadThemeFonts();
        activityList_.reloadThemeFonts();if(freeGamesInitialized_)freeGamesList_.reloadThemeFonts();if(demoSceneInitialized_)demoSceneList_.reloadThemeFonts();activityMenu_.reloadThemeFonts();shellView_.reloadThemeFonts();
        screenshots_.reloadThemeFonts();optionsMenu_.shutdown();infoMenu_.shutdown();logMenu_.shutdown();
        textEntry_.shutdown();volumeOverlay_.shutdown();
    }
    systemList_.clearTextures();systemList_.configureConsoleArtwork(defaultThemeDirectory());
    activityMenu_.clearTextures();activityMenu_.configureConsoleArtwork(defaultThemeDirectory(),"activity");
    shellView_.refreshThemeAssets();
    const auto& colors=theme.colors;
    systemList_.setThemeColors(colors);gameList_.setThemeColors(colors);
    favoriteList_.setThemeColors(colors);freeGamesList_.setThemeColors(colors);demoSceneList_.setThemeColors(colors);activityList_.setThemeColors(colors);activityMenu_.setThemeColors(colors);
    shellView_.setThemeColors(colors);optionsMenu_.setThemeColors(colors);infoMenu_.setThemeColors(colors);
    logMenu_.setThemeColors(colors);textEntry_.setThemeColors(colors);volumeOverlay_.setThemeColors(colors);
    screenshots_.setThemeColors(colors);gameTransition_.setThemeColors(colors);tabTransition_.setThemeColors(colors);
    optionsMenu_.setNativeThemeName(theme.name);
    std::array<std::vector<std::filesystem::path>,3> clips;
    const char* names[]={"navigation-select-tick.wav","button-beep-tap.wav","navigation-menu-select.wav"};
    for(unsigned i=0;i<3;++i)clips[i]=themeAssetCandidates(std::string("sounds/")+names[i],defaultThemeDirectory()/"sounds"/names[i]);
    uiSounds_.setThemeSources(std::move(clips));redraw_=true;
}
void Application::openNativeThemes(){
    nativeThemes_=NativeThemeRepository(defaultThemeDirectory().parent_path(),configDirectory_/"themes").list();
    std::vector<std::string> labels;int applied=0;
    for(std::size_t i=0;i<nativeThemes_.size();++i){labels.push_back(tr(nativeThemes_[i].name.c_str()));if(nativeThemes_[i].id==settings_.nativeThemeId())applied=static_cast<int>(i);}
    labels.push_back(std::string(tr("High contrast"))+": "+tr(settings_.highContrast()?"ON":"OFF"));
    utility_=Utility::NativeThemes;optionsMenu_.openUtility(tr("NATIVE THEME"),std::move(labels));
    std::vector<ThemeColors> previews;
    for(const auto& theme:nativeThemes_)previews.push_back(withHighContrast(theme,settings_.highContrast()).colors);
    const auto current=NativeThemeRepository(defaultThemeDirectory().parent_path(),configDirectory_/"themes").load(settings_.nativeThemeId());
    previews.push_back(withHighContrast(current,!settings_.highContrast()).colors);
    optionsMenu_.setUtilityThemePreviews(std::move(previews));
    optionsMenu_.setUtilityActive(applied);optionsMenu_.setUtilitySelection(applied);
}
bool Application::handleNativeThemeUtility(OptionsMenu::Request request){
    if(utility_!=Utility::NativeThemes)return false;
    if(request==OptionsMenu::Request::UtilityBack){utility_=Utility::None;optionsMenu_.openTheme();return true;}
    if(request!=OptionsMenu::Request::UtilitySelect)return true;
    const auto index=static_cast<std::size_t>(optionsMenu_.utilitySelection());if(index>nativeThemes_.size())return true;
    try{
        auto candidate=settings_;
        const bool contrastRow=index==nativeThemes_.size();
        if(contrastRow)candidate.setHighContrast(!candidate.highContrast());
        else candidate.setNativeTheme(nativeThemes_[index].id);
        candidate.save(configDirectory_/"launcher.xml");settings_=std::move(candidate);
        applyNativeTheme(NativeThemeRepository(defaultThemeDirectory().parent_path(),configDirectory_/"themes").load(settings_.nativeTheme));
        openNativeThemes();if(contrastRow)optionsMenu_.setUtilitySelection(static_cast<int>(nativeThemes_.size()));
        notify("Theme applied");
    }catch(const std::exception& error){notify(error.what(),true);}
    return true;
}
