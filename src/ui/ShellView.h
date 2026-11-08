#pragma once
#include "app/Navigation.h"
#include "TextRenderer.h"
#include "ControlHints.h"
#include "ActionToast.h"
#include "SystemListView.h"
#include "ThemeAssets.h"
#include <array>
#include <algorithm>

// Static, cached shell chrome; never scans games or queries system services.
class ShellView {
public:
    static constexpr int navigationHeight=36;
    ~ShellView() { shutdown(); }
    bool initialize();
    void reloadThemeFonts(){if(font_){shutdown();initialize();}}
    void setThemeColors(const ThemeColors& colors){colors_=colors;toolsList_.setThemeColors(colors);toast_.setThemeColors(colors);footer_.setThemeColors(colors);for(auto& text:text_)text.clear();}
    void renderNavigation(SDL_Renderer* renderer, int width, int height, Navigation::Section section);
    void renderSection(SDL_Renderer* renderer, int width, int height, Navigation::Section section);
    static constexpr int toolCount=12;
    // Action IDs stay stable; presentation order keeps Logs/About last.
    inline static constexpr std::array<int,toolCount> toolOrder{{0,1,2,3,4,5,6,7,10,11,8,9}};
    void previousTool() { selectedTool_ = toolOrder[(toolPosition()+toolCount-1)%toolCount]; }
    void nextTool() { selectedTool_ = toolOrder[(toolPosition()+1)%toolCount]; }
    void resetSelection() { selectedTool_=0; }
    void selectTool(int index) { if(index>=0 && index<toolCount)selectedTool_=index; }
    int selectedTool() const { return selectedTool_; }
    void renderFooter(SDL_Renderer* renderer,int width,int height,ControlHints::Context context) { footer_.render(renderer,font_,width,height,context); }
    void showToast(std::string_view message,Uint32 now,bool error=false) { toast_.show(message,now,error); }
    bool updateToast(Uint32 now) { return toast_.update(now); }
    bool isArtworkAnimating() const { return toolsList_.isAnimating(); }
    bool isToastAnimating() const { return toast_.isAnimating(); }
    void setArtworkAnimationsEnabled(bool enabled){toolsList_.setAnimationsEnabled(enabled);}
    void updateArtworkAnimation(Uint32 now,bool visible){toolsList_.updateArtworkAnimation(now,visible);}
    void setToastAnimationsEnabled(bool enabled) { toast_.setAnimationsEnabled(enabled); }
    void renderToast(SDL_Renderer* renderer,int width,int height) { toast_.render(renderer,notificationFont_,width,height); }
    void refreshThemeAssets(){toolsList_.clearTextures();toolsList_.configureConsoleArtwork(defaultThemeDirectory(),"tools");}
    void clearTextures();
    void shutdown();
private:
    int toolPosition() const {return static_cast<int>(std::find(toolOrder.begin(),toolOrder.end(),selectedTool_)-toolOrder.begin());}
    ThemeColors colors_=defaultThemeColors;
    TTF_Font* font_ = nullptr;
    TTF_Font* activeTabFont_=nullptr;
    TTF_Font* notificationFont_=nullptr;
    SystemListView toolsList_;
    std::vector<System> tools_;
    bool toolsInitialized_=false;
    ControlHints footer_;
    ActionToast toast_;
    int selectedTool_ = 0;
    std::array<CenteredText, 9> text_;
};
