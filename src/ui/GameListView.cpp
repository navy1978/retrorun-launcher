#include "GameListView.h"
#include <SDL_image.h>
#include <algorithm>
#include <filesystem>
#include <cmath>
#include <vector>

GameListView::GameListView()
    : system_(nullptr), selectedIndex_(0), titleFont_(nullptr),
      itemFont_(nullptr), smallFont_(nullptr) {}

GameListView::~GameListView() { shutdown(); }

bool GameListView::initialize()
{
    const auto path = findFontPath();
    if (path.empty()) return false;
    titleFont_ = TTF_OpenFont(path.c_str(), 24);
    itemFont_ = TTF_OpenFont(path.c_str(), 22);
    smallFont_ = TTF_OpenFont(path.c_str(), 17);
    return titleFont_ && itemFont_ && smallFont_;
}

void GameListView::shutdown()
{
    clearArtworkCache();
    if (titleFont_) { TTF_CloseFont(titleFont_); titleFont_ = nullptr; }
    if (itemFont_) { TTF_CloseFont(itemFont_); itemFont_ = nullptr; }
    if (smallFont_) { TTF_CloseFont(smallFont_); smallFont_ = nullptr; }
}

void GameListView::setContent(const System* system, std::vector<Game> games)
{
    clearArtworkCache();
    system_ = system;
    games_ = std::move(games);
    selectedIndex_ = 0;
    textDirty_ = true;
}

void GameListView::previous()
{
    if (games_.empty()) return;
    selectedIndex_ = selectedIndex_ == 0 ? games_.size() - 1 : selectedIndex_ - 1;
    textDirty_ = true;
}

void GameListView::next()
{
    if (games_.empty()) return;
    selectedIndex_ = (selectedIndex_ + 1) % games_.size();
    textDirty_ = true;
}

namespace {
int scrollingOffset(int overflow, Uint32 elapsed, float speed)
{
    if (overflow <= 0) return 0;
    const float travel = overflow / speed;
    const float time = std::fmod(elapsed / 1000.0f, 2*travel + 4.0f);
    if (time < 2.0f) return 0;
    if (time < 2.0f + travel) return static_cast<int>((time-2.0f)*speed);
    if (time < 4.0f + travel) return overflow;
    return std::max(0, overflow-static_cast<int>((time-4.0f-travel)*speed));
}
}

void GameListView::clearTextCache()
{
    for (auto& text : textCache_) {
        SDL_DestroyTexture(text.texture);
        text = {};
    }
    textDirty_ = true;
}

void GameListView::cacheText(SDL_Renderer* renderer, int slot, TTF_Font* font,
                             const std::string& text, int wrapWidth)
{
    if (text.empty() || !font) return;
    const SDL_Color color{235,235,240,255};
    SDL_Surface* surface = wrapWidth > 0
        ? TTF_RenderUTF8_Blended_Wrapped(font, text.c_str(), color, static_cast<Uint32>(wrapWidth))
        : TTF_RenderUTF8_Blended(font, text.c_str(), color);
    if (!surface) return;
    auto& cached = textCache_[slot];
    cached.width = surface->w; cached.height = surface->h;
    cached.texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_FreeSurface(surface);
}

void GameListView::prepareText(SDL_Renderer* renderer, int width, int height)
{
    if (!textDirty_ && width == textWidth_ && height == textHeight_) return;
    clearTextCache();
    textWidth_ = width; textHeight_ = height; textStarted_ = SDL_GetTicks();
    cacheText(renderer, 0, titleFont_, system_ ?
        (system_->fullName.empty() ? system_->name : system_->fullName) : "Games");
    cacheText(renderer, 12, smallFont_, "UP / DOWN   A SELECT   B BACK   START OPTIONS");
    cacheText(renderer, 13, smallFont_, "NO ARTWORK");
    cacheText(renderer, 14, itemFont_, "NO GAMES FOUND");
    if (!games_.empty()) {
        const int count = std::min(5, static_cast<int>(games_.size()));
        const int first = std::clamp(static_cast<int>(selectedIndex_)-count/2,
                                     0, static_cast<int>(games_.size())-count);
        for (int row = 0; row < count; ++row) {
            const auto index = static_cast<std::size_t>(first+row);
            const bool selected = index == selectedIndex_;
            cacheText(renderer, 1+row, itemFont_, selected ? "> " + games_[index].name + " <" : games_[index].name);
        }
        const Game& game = games_[selectedIndex_];
        std::string line;
        if (!game.developer.empty()) line = "Sviluppatore: " + game.developer;
        if (!game.publisher.empty()) { if (!line.empty()) line += "  |  "; line += "Editore: " + game.publisher; }
        cacheText(renderer, 6, smallFont_, line);
        line.clear();
        if (!game.genre.empty()) line = "Genere: " + game.genre;
        if (!game.players.empty()) { if (!line.empty()) line += "  |  "; line += "Giocatori: " + game.players; }
        if (game.releaseDate.size() >= 4) { if (!line.empty()) line += "  |  "; line += "Anno: " + game.releaseDate.substr(0, 4); }
        cacheText(renderer, 7, smallFont_, line);
        line.clear();
        if (game.rating >= 0) line = "Valutazione: " + std::to_string(static_cast<int>(std::clamp(game.rating, 0.0f, 1.0f)*100+0.5f)) + "%";
        if (!line.empty()) line += "  |  ";
        line += "Partite: " + std::to_string(game.playCount);
        if (game.favorite) line += "  |  Preferito";
        cacheText(renderer, 8, smallFont_, line);
        cacheText(renderer, 9, smallFont_, game.description, std::max(1, width-2*std::max(16, width/32)));
        cacheText(renderer, 10, smallFont_, "DESCRIZIONE");
        cacheText(renderer, 11, smallFont_, std::to_string(selectedIndex_+1)+" / "+std::to_string(games_.size()));
    }
    textDirty_ = false;
}

void GameListView::drawText(SDL_Renderer* renderer, int slot, const SDL_Rect& bounds,
                            bool vertical, bool centered, Uint8 alpha)
{
    const auto& text = textCache_[slot];
    if (!text.texture || bounds.w <= 0 || bounds.h <= 0) return;
    const Uint32 elapsed = SDL_GetTicks()-textStarted_;
    SDL_Rect src{0,0,std::min(text.width,bounds.w),std::min(text.height,bounds.h)};
    if (vertical) src.y = scrollingOffset(text.height-bounds.h, elapsed, 12.0f);
    else src.x = scrollingOffset(text.width-bounds.w, elapsed, 28.0f);
    SDL_Rect dst{bounds.x,bounds.y,src.w,src.h};
    if (centered && text.width <= bounds.w) dst.x += (bounds.w-src.w)/2;
    if (!vertical) dst.y += (bounds.h-src.h)/2;
    SDL_SetTextureAlphaMod(text.texture, alpha);
    SDL_RenderCopy(renderer, text.texture, &src, &dst);
}

void GameListView::render(SDL_Renderer* renderer, int width, int height)
{
    prepareText(renderer, width, height);
    const int margin = std::max(16, width/32);
    const int fullWidth = width-2*margin;
    drawText(renderer, 0, {margin,4,fullWidth,32}, false, true);
    drawText(renderer, 12, {margin,height-26,fullWidth,22}, false, true, 130);
    if (games_.empty()) {
        drawText(renderer, 14, {margin,height/2-16,fullWidth,32}, false, true, 160);
        return;
    }
    const int top = 44;
    const int artHeight = static_cast<int>(height*0.46f);
    const int artWidth = static_cast<int>(width*0.31f);
    SDL_Rect artBounds{margin,top,artWidth,artHeight};
    const Game& selected = games_[selectedIndex_];
    SDL_Texture* artwork = artworkTexture(renderer, selected.image);
    if (artwork) renderArtwork(renderer, artwork, artBounds);
    else drawText(renderer, 13, {margin,top+artHeight/2-12,artWidth,24}, false, true, 100);

    const int listLeft = margin+artWidth+margin;
    const int listWidth = width-listLeft-margin;
    const int count = std::min(5, static_cast<int>(games_.size()));
    const int first = std::clamp(static_cast<int>(selectedIndex_)-count/2,
                                 0, static_cast<int>(games_.size())-count);
    for (int row = 0; row < count; ++row) {
        const bool selectedRow = static_cast<std::size_t>(first+row) == selectedIndex_;
        const int y = top+(artHeight-count*34)/2+row*34;
        drawText(renderer, row+1, {listLeft,y,listWidth,34}, false, true, selectedRow ? 255 : 110);
    }
    const int metadataTop = top+artHeight+10;
    for (int row = 0; row < 3; ++row)
        drawText(renderer, 6+row, {margin,metadataTop+row*22,fullWidth,22}, false, false, 200);
    const int descriptionTop = metadataTop+3*22+6;
    drawText(renderer, 10, {margin,descriptionTop,fullWidth,20}, false, false, 145);
    SDL_Rect description{margin,descriptionTop+22,fullWidth,height-54-(descriptionTop+22)};
    drawText(renderer, 9, description, true, false, 200);
    drawText(renderer, 11, {margin,height-48,fullWidth,20}, false, true, 150);
}

const Game* GameListView::selectedGame() const
{
    if (games_.empty()) return nullptr;
    return &games_[selectedIndex_];
}

bool GameListView::selectGame(const std::string& path)
{
    for (std::size_t i = 0; i < games_.size(); ++i) {
        if (games_[i].path == path) {
            selectedIndex_ = i;
            textDirty_ = true;
            return true;
        }
    }
    return false;
}

SDL_Texture* GameListView::artworkTexture(SDL_Renderer* renderer, const std::string& path)
{
    if (path.empty()) return nullptr;
    auto found = artworkCache_.find(path);
    if (found != artworkCache_.end()) return found->second;
    SDL_Texture* texture = IMG_LoadTexture(renderer, path.c_str());
    // Cache a failed load too; missing artwork must not hit the disk every frame.
    artworkCache_[path] = texture;
    return texture;
}

void GameListView::clearArtworkCache()
{
    clearTextCache();
    for (auto& entry : artworkCache_) SDL_DestroyTexture(entry.second);
    artworkCache_.clear();
}

void GameListView::renderArtwork(SDL_Renderer* renderer, SDL_Texture* texture,
                                 const SDL_Rect& bounds)
{
    int w = 0, h = 0;
    if (SDL_QueryTexture(texture, nullptr, nullptr, &w, &h) != 0 || w <= 0 || h <= 0) return;
    const float scale = std::min(static_cast<float>(bounds.w) / w,
                                 static_cast<float>(bounds.h) / h);
    SDL_Rect dst{0, 0, static_cast<int>(w * scale), static_cast<int>(h * scale)};
    dst.x = bounds.x + (bounds.w - dst.w) / 2;
    dst.y = bounds.y;
    SDL_Rect frame{dst.x-2,dst.y-2,dst.w+4,dst.h+4};
    SDL_SetRenderDrawColor(renderer, 150, 150, 155, 255);
    SDL_RenderDrawRect(renderer, &frame);
    SDL_RenderCopy(renderer, texture, nullptr, &dst);
}

std::string GameListView::findFontPath() const
{
    const std::vector<std::string> candidates = {
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/System/Library/Fonts/Supplemental/Arial Unicode.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf",
        "/usr/share/fonts/liberation/LiberationSans-Regular.ttf"
    };
    for (const auto& path : candidates)
        if (std::filesystem::exists(path)) return path;
    return {};
}
