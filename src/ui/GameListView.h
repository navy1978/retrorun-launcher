#pragma once
#include "model/Game.h"
#include "model/System.h"
#include <SDL.h>
#include <SDL_ttf.h>
#include <cstddef>
#include <string>
#include <vector>

class GameListView
{
public:
    GameListView();
    ~GameListView();

    bool initialize();
    void shutdown();
    void setContent(const System* system, std::vector<Game> games);
    void previous();
    void next();
    void render(SDL_Renderer* renderer, int width, int height) const;
    const Game* selectedGame() const;

private:
    std::string findFontPath() const;
    static std::string metadataLine(const Game& game);

    const System* system_;
    std::vector<Game> games_;
    std::size_t selectedIndex_;

    TTF_Font* titleFont_;
    TTF_Font* itemFont_;
    TTF_Font* smallFont_;
};
