#pragma once
#include "app/Navigation.h"
#include "TextRenderer.h"
#include <array>

// Static, cached shell chrome; never scans games or queries system services.
class ShellView {
public:
    ~ShellView() { shutdown(); }
    bool initialize();
    void renderNavigation(SDL_Renderer* renderer, int width, int height, Navigation::Section section);
    void renderSection(SDL_Renderer* renderer, int width, int height, Navigation::Section section);
    void previousTool() { selectedTool_ = 1-selectedTool_; }
    void nextTool() { selectedTool_ = 1-selectedTool_; }
    int selectedTool() const { return selectedTool_; }
    void clearTextures();
    void shutdown();
private:
    TTF_Font* font_ = nullptr;
    int selectedTool_ = 0;
    std::array<CenteredText, 8> text_;
};
