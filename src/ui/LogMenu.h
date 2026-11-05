#pragma once
#include "TextRenderer.h"
#include "LogLine.h"
#include "platform/LogReader.h"
#include "config/RetroRunDiagnostics.h"
#include <array>
#include <deque>
#include <vector>

class LogMenu {
public:
    enum class Action { Up,Down,Left,Right,PageUp,PageDown,Accept,Back };
    enum class Result { None,Saved,Failed };
    ~LogMenu(){shutdown();}
    void setThemeColors(const ThemeColors& colors){colors_=colors;clearTextures();}
    void open(const std::filesystem::path& config,const std::filesystem::path& testLog={});
    void close();
    bool isOpen()const{return open_;}
    bool isViewer()const{return viewer_;}
    Result handle(Action action);
    void setPageTriggers(bool up,bool down,Uint32 now);
    bool updatePaging(Uint32 now);
    void render(SDL_Renderer* renderer,int width,int height);
    void clearTextures();
    void shutdown();
private:
    ThemeColors colors_=defaultThemeColors;
    void loadPage(int direction);
    void prepareLines(int width);
    bool scrollPage(int direction);
    int triggerDirection_=0;
    bool triggerRepeating_=false;
    Uint32 triggerAt_=0;
    bool open_=false,viewer_=false,fontAttempted_=false,alignEnd_=false;
    int selected_=0,scroll_=0,rows_=1,wrappedWidth_=0;
    std::filesystem::path config_,testLog_;
    RetroRunDiagnostics diagnostics_;
    std::string status_;
    LogReader reader_;
    LogPage page_;
    std::vector<std::string> lines_;
    TTF_Font* font_=nullptr;
    TTF_Font* bodyFont_=nullptr;
    std::array<CenteredText,12> labels_;
    std::deque<LogLine> visible_;
};
