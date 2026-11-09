#pragma once
#include "model/System.h"
#include "model/ThemeOptions.h"
#include "TextRenderer.h"
#include "ConsoleArtwork.h"
#include <array>
#include <SDL.h>
#include <SDL_ttf.h>
#include <cstddef>
#include <string>
#include <vector>
#include <filesystem>
#include <optional>

class SystemListView
{
public:
    SystemListView();
    ~SystemListView();

    bool initialize();
    void reloadThemeFonts(){if(itemFont_){shutdown();initialize();}}
    void shutdown();
    void clearTextures();
    void configureConsoleArtwork(const std::filesystem::path& theme,const std::string& section="systems") { consoleArtwork_.configure(theme,section); }
    void useMenuLabels(const std::filesystem::path& theme) { menuLabels_=true;iconDirectory_=theme/"icons/menu";clearTextures(); }
    void setSystemNames(bool enabled){systemNames_=enabled;}
    void setThemeColors(const ThemeColors& colors) { colors_=colors; }
    void setSystems(const std::vector<System>* systems);
    // Opt-in for Systems only; the application supplies the configured path.
    void setEmptyHelp(const std::string& exampleRomFolder) { emptyHelp_=true; exampleRomFolder_=exampleRomFolder; }
    void setGameCount(std::optional<std::size_t> count);
    void setStorageLabel(std::string label){storageLabel_=std::move(label);updatePositionLabel();}
    void resetSelection();
    void previous();
    void next();
    void setAnimationsEnabled(bool enabled) { accentEnabled_=enabled;consoleArtwork_.setAnimationsEnabled(enabled); } // Rows stay static.
    void updateArtworkAnimation(Uint32 now,bool visible) const { consoleArtwork_.updateAnimation(now,visible); }
    void setTransition(SystemTransition) {}
    bool isAnimating() const { return consoleArtwork_.isAnimating() || (accentEnabled_ && SDL_GetTicks()-accentAt_<300); }
    void render(SDL_Renderer* renderer, int width, int height) const;
    const System* selectedSystem() const;
    bool selectSystem(const std::string& name);

private:
    std::size_t wrappedIndex(int offset) const;
    void move(int direction);
    std::string findFontPath() const;
    SDL_Texture* icon(SDL_Renderer* renderer, int slot, const std::string& name) const;

    const std::vector<System>* systems_;
    std::size_t selectedIndex_;
    Uint32 accentAt_=0;bool accentEnabled_=false;
    std::string gameCountLabel_;
    std::string positionLabel_,storageLabel_;
    bool emptyHelp_=false;
    bool menuLabels_=false;
    bool systemNames_=false;
    std::string exampleRomFolder_;
    void updatePositionLabel();

    void drawDescription(SDL_Renderer*,std::string_view,SDL_Rect)const;
    mutable std::array<CenteredText, 3> descriptionTextures_;
    mutable std::string descriptionText_;
    mutable std::vector<std::string> descriptionLines_;
    mutable int descriptionWidth_=0;
    mutable std::array<CenteredText, 8> textCache_;
    mutable std::array<CenteredText, 7> variantLabels_;
    ConsoleArtwork consoleArtwork_;
    ThemeColors colors_=defaultThemeColors;
    struct Icon { std::string name; SDL_Texture* texture = nullptr; SDL_Rect ink{}; };
    mutable std::array<Icon, 6> icons_;
    std::filesystem::path iconDirectory_;
    TTF_Font* titleFont_;
    TTF_Font* itemFont_;
    TTF_Font* smallFont_;
};
