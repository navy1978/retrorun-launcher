#pragma once
#include "app/Navigation.h"
#include "TextRenderer.h"
#include "ControlHints.h"
#include "ActionToast.h"
#include "SystemListView.h"
#include <array>

// Static, cached shell chrome; never scans games or queries system services.
class ShellView {
public:
    ~ShellView() { shutdown(); }
    bool initialize();
    void renderNavigation(SDL_Renderer* renderer, int width, int height, Navigation::Section section);
    void renderSection(SDL_Renderer* renderer, int width, int height, Navigation::Section section);
    void previousTool() { selectedTool_ = (selectedTool_+2)%3; }
    void nextTool() { selectedTool_ = (selectedTool_+1)%3; }
    int selectedTool() const { return selectedTool_; }
    void renderFooter(SDL_Renderer* renderer,int width,int height,ControlHints::Context context) { footer_.render(renderer,font_,width,height,context); }
    void showToast(std::string_view message,Uint32 now,bool error=false) { toast_.show(message,now,error); }
    bool updateToast(Uint32 now) { return toast_.update(now); }
    bool isToastAnimating() const { return toast_.isAnimating(); }
    void setToastAnimationsEnabled(bool enabled) { toast_.setAnimationsEnabled(enabled); }
    void renderToast(SDL_Renderer* renderer,int width,int height) { toast_.render(renderer,font_,width,height); }
    void clearTextures();
    void shutdown();
private:
    TTF_Font* font_ = nullptr;
    SystemListView toolsList_;
    std::vector<System> tools_;
    bool toolsInitialized_=false;
    ControlHints footer_;
    ActionToast toast_;
    int selectedTool_ = 0;
    std::array<CenteredText, 9> text_;
};
