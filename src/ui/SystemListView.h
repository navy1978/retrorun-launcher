#pragma once
#include "model/System.h"
#include "TextRenderer.h"
#include <array>
#include <SDL.h>
#include <SDL_ttf.h>
#include <cstddef>
#include <string>
#include <vector>
#include <filesystem>

class SystemListView
{
public:
    SystemListView();
    ~SystemListView();

    bool initialize();
    void shutdown();
    void clearTextures();
    void setSystems(const std::vector<System>* systems);
    void previous();
    void next();
    void render(SDL_Renderer* renderer, int width, int height) const;
    const System* selectedSystem() const;
    bool selectSystem(const std::string& name);

private:
    std::size_t wrappedIndex(int offset) const;
    std::string findFontPath() const;
    SDL_Texture* icon(SDL_Renderer* renderer, int slot, const std::string& name) const;

    const std::vector<System>* systems_;
    std::size_t selectedIndex_;

    mutable std::array<CenteredText, 11> textCache_;
    struct Icon { std::string name; SDL_Texture* texture = nullptr; };
    mutable std::array<Icon, 7> icons_;
    std::filesystem::path iconDirectory_;
    TTF_Font* titleFont_;
    TTF_Font* itemFont_;
    TTF_Font* smallFont_;
};
