#pragma once
#include "TextRenderer.h"
#include "platform/SystemInfo.h"
#include "platform/GameFileInfo.h"
#include "FramedImage.h"
#include "model/Game.h"
#include "model/DateTimeOptions.h"
#include <functional>
#include <SDL.h>
#include <SDL_ttf.h>
#include <array>
#include <deque>
#include <string>
#include <vector>
#include <filesystem>

class InfoMenu {
public:
    enum class Action { Up, Down, Accept, Back };
    enum class Page { Closed, Menu, Info, Credits, QuickInfo, GameInfo };
    ~InfoMenu() { shutdown(); }
    void open();
    void setCoverAnimations(bool enabled){gameImage_.setAnimationsEnabled(enabled);}
    bool updateCover(Uint32 now,bool visible){return gameImage_.updateReflection(now,visible && page_==Page::GameInfo);}
    bool coverMoving()const{return page_==Page::GameInfo && gameImage_.reflectionMoving();}
    void setCoverStyle(CoverStyle style) { gameImage_.setCoverStyle(style); }
    void close();
    void openQuickInfo();
    bool setInformation(SystemInformation information);
    bool setQuickStatus(const QuickInfoStatus& status);
    void setThemeColors(const ThemeColors& colors);
    void openGame(const Game& game,const std::string& system,bool favorite,
                  std::function<SDL_Texture*(SDL_Renderer*)> artwork,SDL_Point reference={1,1},
                  const GameFileInfo& file={});
    void handle(Action action);
    bool isOpen() const { return page_ != Page::Closed; }
    bool isScrolling() const { return page_ == Page::Credits; }
    Page page() const { return page_; }
    std::uint64_t revision() const { return revision_; }
    bool expandedArtwork() const { return expandedArtwork_; }
    bool fastScrolling() const { return fast_; }
    void render(SDL_Renderer* renderer, int width, int height);
    void clearTextures();
    void shutdown();
private:
    struct Line { SDL_Texture* texture=nullptr; SDL_Texture* value=nullptr;
        int width=0,height=0,textHeight=0,valueWidth=0,valueHeight=0,y=0; };
    struct InfoRow { std::string label,value,available; CenteredText labelText,valueText,availableText;
        bool section=false;std::optional<CapacityInfo> capacity; };
    std::deque<InfoRow> infoRows_;
    int infoViewportHeight_=0,infoLabelWidth_=0;
    SystemInformation information_;
    QuickInfoStatus quickStatus_;
    int quickBatteryTextWidth_=-1;
    ThemeColors colors_=defaultThemeColors;
    void loadContent();
    void setCapacityRow(InfoRow& row,const CapacityInfo& capacity);
    void clearBodyTextures();
    void prepareBody(SDL_Renderer* renderer,int width);
    Page page_=Page::Closed;
    std::uint64_t revision_=0;
    int selected_=0;
    TTF_Font* font_=nullptr;
    TTF_Font* quickFont_=nullptr;
    bool quickFontAttempted_=false;
    bool fontAttempted_=false,fast_=false;
    std::array<CenteredText,5> labels_;
    std::array<CenteredText,8> quickText_;
    std::array<SDL_Texture*,4> quickIcons_{};
    bool iconsAttempted_=false;
    std::vector<std::string> content_;
    std::vector<bool> gameHeadings_;
    std::size_t descriptionBegin_=0,descriptionEnd_=0;
    std::function<SDL_Texture*(SDL_Renderer*)> gameArtwork_;
    FramedImage gameImage_;
    SDL_Point gameShape_{1,1};
    bool expandedArtwork_=false;
    int gameViewportHeight_=0;
    std::vector<Line> body_;
    int bodyWidth_=0,bodyHeight_=0;
    double position_=0;
    Uint32 lastTick_=0;
};
