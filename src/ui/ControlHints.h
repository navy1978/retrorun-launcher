#pragma once
#include "TextRenderer.h"
#include <array>
#include <string>

// One cached, contextual footer. No input handling or platform queries.
class ControlHints {
public:
    static inline int height=54;
    enum class Context { Ports,DemoScene,FreeGames,DemoCatalog,FreeGameCatalog,Systems, Games, Favorites, Tools, Activity, Menu, Confirm, Info, Back,
                         Credits, CreditsFast, Scraping, Result, Busy, GameDetails, GameArtwork, Logs, ZonePicker, Display, Screenshots, ScreenshotExpanded, RecentGames,ControllerTest,Search,Achievements,DateTimePicker,FileManager,FileImageFit,FileImageNative,FileText,Manual,SaveStates,Archive,Media,MediaChannels,ArchiveImageFit,TextViewer };
    enum class Button { A, B, X, Y,Vertical, Horizontal, Shoulder, Trigger, RightShoulder, RightTrigger, Start, Select };
    void setThemeColors(const ThemeColors& colors){colors_=colors;clear();}
    void render(SDL_Renderer* renderer,TTF_Font* font,int width,int screenHeight,Context context);
    void clear();
    void setSwapMenuAB(bool enabled) { if (swapMenuAB_!=enabled) { swapMenuAB_=enabled;clear(); } }
private:
    ThemeColors colors_=defaultThemeColors;
    struct Hint {
        Button button=Button::A;
        const char* key="";
        std::string action;
        int x=0,badgeWidth=0,labelWidth=0,gap=0;
        CenteredText keyText,actionText;
    };
    void prepare(TTF_Font* font,int width,Context context);
    std::array<Hint,8> hints_;
    bool swapMenuAB_=false;
    int count_=0,width_=0;
    Context context_=Context::Busy;
    TTF_Font* font_=nullptr;
    std::string language_;
};
