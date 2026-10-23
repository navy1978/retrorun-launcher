#pragma once
#include "TextRenderer.h"
#include "platform/SystemInfo.h"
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
    void setCoverStyle(CoverStyle style) { gameImage_.setCoverStyle(style); }
    void close();
    void openQuickInfo();
    using InformationProvider=std::function<std::vector<std::string>()>;
    void setInformationProvider(InformationProvider provider) { informationProvider_=std::move(provider);staticInfo_.clear();clearBodyTextures();if(page_==Page::Info)loadContent(); }
    using StatusProvider=std::function<QuickInfoStatus(bool,DateFormat)>;
    void setStatusProvider(StatusProvider provider) { statusProvider_=std::move(provider);sampledOnce_=false; }
    void setClockStyle(bool clock24Hour,DateFormat format){clock24Hour_=clock24Hour;dateFormat_=format;sampledOnce_=false;}
    void setThemeColors(const ThemeColors& colors);
    void openGame(const Game& game,const std::string& system,bool favorite,
                  std::function<SDL_Texture*(SDL_Renderer*)> artwork,SDL_Point reference={1,1},
                  const std::filesystem::path& romRoot={});
    bool update(Uint32 now);
    void handle(Action action);
    bool isOpen() const { return page_ != Page::Closed; }
    bool isScrolling() const { return page_ == Page::Credits; }
    Page page() const { return page_; }
    bool expandedArtwork() const { return expandedArtwork_; }
    bool fastScrolling() const { return fast_; }
    void render(SDL_Renderer* renderer, int width, int height);
    void clearTextures();
    void shutdown();
private:
    struct Line { SDL_Texture* texture=nullptr; SDL_Texture* value=nullptr;
        int width=0,height=0,textHeight=0,valueWidth=0,valueHeight=0,y=0; };
    struct InfoRow { std::string label,value; CenteredText labelText,valueText; };
    std::deque<InfoRow> infoRows_;
    int infoViewportHeight_=0,infoLabelWidth_=0;
    InformationProvider informationProvider_;
    StatusProvider statusProvider_;
    QuickInfoStatus quickStatus_;
    ThemeColors colors_=defaultThemeColors;
    void loadContent();
    const std::vector<std::string>& staticInformation();
    void clearBodyTextures();
    void prepareBody(SDL_Renderer* renderer,int width);
    Page page_=Page::Closed;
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
    std::function<SDL_Texture*(SDL_Renderer*)> gameArtwork_;
    FramedImage gameImage_;
    SDL_Point gameShape_{1,1};
    bool expandedArtwork_=false;
    int gameViewportHeight_=0;
    std::vector<std::string> staticInfo_;
    Uint32 sampled_=0;
    bool sampledOnce_=false;
    bool clock24Hour_=true;
    DateFormat dateFormat_=DateFormat::YearMonthDay;
    std::vector<Line> body_;
    int bodyWidth_=0,bodyHeight_=0;
    double position_=0;
    Uint32 lastTick_=0;
};
