#pragma once
#include "model/Game.h"
#include "model/System.h"
#include <SDL.h>
#include <SDL_ttf.h>
#include <cstddef>
#include <string>
#include <unordered_map>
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
    void render(SDL_Renderer* renderer, int width, int height);
    const Game* selectedGame() const;
    // Textures belong to the renderer. Metadata, fonts and selection survive.
    void clearArtworkCache();

private:
    std::string findFontPath() const;
    static std::string metadataLine(const Game& game);
    SDL_Texture* artworkTexture(SDL_Renderer* renderer, const std::string& path);
    static void renderArtwork(SDL_Renderer* renderer, SDL_Texture* texture, const SDL_Rect& bounds);

    const System* system_;
    std::vector<Game> games_;
    std::size_t selectedIndex_;

    TTF_Font* titleFont_;
    TTF_Font* itemFont_;
    TTF_Font* smallFont_;
    std::unordered_map<std::string, SDL_Texture*> artworkCache_;
};
