#pragma once
#include "model/System.h"
#include "model/ThemeOptions.h"
#include "TextRenderer.h"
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
    void shutdown();
    void clearTextures();
    void setSystems(const std::vector<System>* systems);
    void setGameCount(std::optional<std::size_t> count);
    void previous();
    void next();
    void setAnimationsEnabled(bool enabled) { animationsEnabled_=enabled; direction_=0; }
    void setTransition(SystemTransition transition) { transition_=transition; direction_=0; }
    bool isAnimating() const { return animationsEnabled_ && systems_ && !systems_->empty(); }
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
    std::string gameCountLabel_;
    std::string positionLabel_;
    void updatePositionLabel();

    mutable std::array<CenteredText, 5> textCache_;
    struct Icon { std::string name; SDL_Texture* texture = nullptr; };
    mutable std::array<Icon, 2> icons_;
    bool animationsEnabled_ = false;
    SystemTransition transition_=SystemTransition::Slide;
    std::size_t outgoingIndex_ = 0;
    int direction_ = 0;
    Uint32 transitionStarted_ = 0;
    std::filesystem::path iconDirectory_;
    TTF_Font* titleFont_;
    TTF_Font* itemFont_;
    TTF_Font* smallFont_;
};
