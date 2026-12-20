#pragma once
#include "SectionHeading.h"
#include "app/Navigation.h"
#include "TextRenderer.h"
#include "ControlHints.h"
#include "ActionToast.h"
#include "SystemListView.h"
#include "ThemeAssets.h"
#include <array>
#include <algorithm>
#include <random>

// Static, cached shell chrome; never scans games or queries system services.
class ShellView {
public:
    ~ShellView() { shutdown(); }
    bool initialize();
    void reloadThemeFonts(){if(font_){shutdown();initialize();}}
    void setThemeColors(const ThemeColors& colors){colors_=colors;toolsList_.setThemeColors(colors);toast_.setThemeColors(colors);footer_.setThemeColors(colors);for(auto& text:text_)text.clear();}
    void renderLocation(SDL_Renderer* renderer,int width,int height,const std::string& path);
    void renderNavigation(SDL_Renderer* renderer, int width, int height, Navigation::Section section, unsigned hiddenTabs=0);
    void renderSection(SDL_Renderer* renderer, int width, int height, Navigation::Section section);
    static constexpr int toolCount=10,extraCount=4;
    inline static constexpr std::array<int,toolCount> toolOrder{{0,1,2,4,5,6,7,8,13,9}};
    inline static constexpr std::array<int,extraCount> extraOrder{{3,10,11,12}};
    void setExtraMode(bool extra){if(extraMode_!=extra){extraMode_=extra;toolsContentDirty_=true;}}
    void previousTool(){selectTool(activeId((toolPosition()+activeCount()-1)%activeCount()));toolDirection_=-1;}
    void nextTool(){selectTool(activeId((toolPosition()+1)%activeCount()));toolDirection_=1;}
    void resetSelection(){if(extraMode_)selectedExtra_=3;else selectedTool_=0;}
    void selectTool(int index){if(index==3 || index==10 || index==11 || index==12)selectedExtra_=index;else if(index>=0 && index<=13)selectedTool_=index;}
    int selectedTool()const{return extraMode_?selectedExtra_:selectedTool_;}
    void renderBackground(SDL_Renderer* renderer,int width,int height,SDL_Color tint,Uint32 now,bool animate);
    void setSwapMenuAB(bool enabled) { footer_.setSwapMenuAB(enabled); }
    void renderFooter(SDL_Renderer* renderer,int width,int height,ControlHints::Context context) { footer_.render(renderer,font_,width,height,context); }
    void showToast(std::string_view message,Uint32 now,bool error=false) { toast_.show(message,now,error); }
    bool updateToast(Uint32 now) { return toast_.update(now); }
    bool isArtworkAnimating() const { return toolsList_.isAnimating(); }
    bool isToastAnimating() const { return toast_.isAnimating(); }
    void setArtworkStartGate(std::function<bool()> gate){toolsList_.setArtworkStartGate(std::move(gate));}
    void setArtworkCue(std::function<void(ArtworkAnimator::Cue)> cue){toolsList_.setArtworkCue(std::move(cue));}
    void setArtworkAnimationsEnabled(bool enabled){toolsList_.setAnimationsEnabled(enabled);}
    void updateArtworkAnimation(Uint32 now,bool visible){toolsList_.updateArtworkAnimation(now,visible);}
    void setToastAnimationsEnabled(bool enabled) { toast_.setAnimationsEnabled(enabled); }
    void renderToast(SDL_Renderer* renderer,int width,int height) { toast_.render(renderer,notificationFont_,width,height); }
    void refreshThemeAssets(){toolsList_.clearTextures();toolsList_.configureConsoleArtwork(defaultThemeDirectory(),"tools");}
    void clearTextures();
    void shutdown();
private:
    SectionHeading heading_;
    SDL_Texture* backgroundGradient_=nullptr;
    std::mt19937 backgroundRandom_{static_cast<std::mt19937::result_type>(SDL_GetPerformanceCounter())};
    Uint32 backgroundCycle_=0;
    int backgroundDirection_=-1;
    int activeCount()const{return extraMode_?extraCount:toolCount;}
    int activeId(int position)const{return extraMode_?extraOrder[position]:toolOrder[position];}
    int toolPosition()const{for(int i=0;i<activeCount();++i)if(activeId(i)==selectedTool())return i;return 0;}
    bool extraMode_=false,toolsContentDirty_=true;
    int selectedExtra_=3;
    int toolDirection_=0;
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
