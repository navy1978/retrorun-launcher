#pragma once
#include "app/Navigation.h"
#include "TextRenderer.h"
#include "ControlHints.h"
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
    void clearTextures();
    void shutdown();
private:
    TTF_Font* font_ = nullptr;
    TTF_Font* toolsFont_=nullptr;
    bool toolsFontAttempted_=false;
    std::string fontPath_;
    ControlHints footer_;
    int selectedTool_ = 0;
    std::array<CenteredText, 9> text_;
};
