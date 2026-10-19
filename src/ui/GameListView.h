#pragma once
#include "model/Game.h"
#include "model/System.h"
#include <SDL.h>
#include <SDL_ttf.h>
#include <cstddef>
#include <string>
#include <unordered_map>
#include <vector>
#include <array>
#include <memory>

class GameListView
{
public:
    GameListView();
    ~GameListView();

    bool initialize();
    void shutdown();
    void setContent(const System* system, std::vector<Game> games);
    void setSharedContent(const System* system, std::shared_ptr<const std::vector<Game>> games);
    void previous();
    void next();
    void render(SDL_Renderer* renderer, int width, int height);
    const Game* selectedGame() const;
    const System* system() const { return system_; }
    bool selectGame(const std::string& path);
    // Textures belong to the renderer. Metadata, fonts and selection survive.
    void clearArtworkCache();
    bool hasScrollingText() const { return scrollingText_; }

private:
    std::string findFontPath() const;
    struct TextTexture { SDL_Texture* texture = nullptr; int width = 0, height = 0; };
    void clearTextCache();
    void prepareText(SDL_Renderer* renderer, int width, int height);
    void cacheMetadata(SDL_Renderer* renderer, const Game& game);
    void cacheText(SDL_Renderer* renderer, int slot, TTF_Font* font,
                   const std::string& text, int wrapWidth = 0);
    void drawText(SDL_Renderer* renderer, int slot, const SDL_Rect& bounds,
                  bool vertical = false, bool centered = false, Uint8 alpha = 255);
    SDL_Texture* artworkTexture(SDL_Renderer* renderer, const std::string& path);

    const System* system_;
    const std::vector<Game>& games() const;
    std::shared_ptr<const std::vector<Game>> games_;
    std::size_t selectedIndex_;

    TTF_Font* titleFont_;
    TTF_Font* itemFont_;
    TTF_Font* smallFont_;
    std::unordered_map<std::string, SDL_Texture*> artworkCache_;
    std::array<TextTexture, 15> textCache_{};
    int textWidth_ = 0, textHeight_ = 0;
    bool textDirty_ = true;
    bool scrollingText_ = false;
    Uint32 textStarted_ = 0;
};
