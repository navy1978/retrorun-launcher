#include "GameListView.h"
#include "TextRenderer.h"
#include <SDL_image.h>
#include <algorithm>
#include <filesystem>
#include <sstream>
#include <vector>

GameListView::GameListView()
    : system_(nullptr), selectedIndex_(0), titleFont_(nullptr),
      itemFont_(nullptr), smallFont_(nullptr) {}

GameListView::~GameListView() { shutdown(); }

bool GameListView::initialize()
{
    const auto path = findFontPath();
    if (path.empty()) return false;
    titleFont_ = TTF_OpenFont(path.c_str(), 32);
    itemFont_ = TTF_OpenFont(path.c_str(), 24);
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
}

void GameListView::previous()
{
    if (games_.empty()) return;
    selectedIndex_ = selectedIndex_ == 0 ? games_.size() - 1 : selectedIndex_ - 1;
}

void GameListView::next()
{
    if (games_.empty()) return;
    selectedIndex_ = (selectedIndex_ + 1) % games_.size();
}

void GameListView::render(SDL_Renderer* renderer, int width, int height)
{
    const std::string title = system_ ?
        (system_->fullName.empty() ? system_->name : system_->fullName) : "Games";

    drawCenteredText(renderer, titleFont_, title, width / 2,
                     static_cast<int>(height * 0.075f));

    if (games_.empty()) {
        drawCenteredText(renderer, itemFont_, "NO GAMES FOUND", width / 2, height / 2, 160);
    } else {
        const Game& selected = games_[selectedIndex_];
        const int margin = std::max(24, width / 32);
        const int top = static_cast<int>(height * 0.16f);
        const int bottom = static_cast<int>(height * 0.88f);
        const int contentHeight = bottom - top;
        const int artWidth = static_cast<int>(width * 0.31f);
        SDL_Rect artBounds{margin, top, artWidth, contentHeight};

        SDL_SetRenderDrawColor(renderer, 30, 30, 36, 255);
        SDL_RenderFillRect(renderer, &artBounds);

        SDL_Texture* artwork = artworkTexture(renderer, selected.image);
        if (artwork) {
            renderArtwork(renderer, artwork, artBounds);
        } else {
            drawCenteredText(renderer, smallFont_, "NO ARTWORK",
                             artBounds.x + artBounds.w / 2,
                             artBounds.y + artBounds.h / 2, 90);
        }

        const int listLeft = artBounds.x + artBounds.w + margin;
        const int listWidth = width - listLeft - margin;
        const int listCenter = listLeft + listWidth / 2;
        constexpr int visible = 5;
        const int half = visible / 2;

        for (int row = -half; row <= half; ++row) {
            int index = static_cast<int>(selectedIndex_) + row;
            while (index < 0) index += static_cast<int>(games_.size());
            index %= static_cast<int>(games_.size());
            const bool isSelected = row == 0;
            std::string label = isSelected ? ">  " : "   ";
            label += games_[static_cast<std::size_t>(index)].name;
            if (isSelected) label += "  <";
            drawCenteredText(renderer, itemFont_, label, listCenter,
                             top + 38 + (row + half) * 42,
                             isSelected ? 255 : 105);
        }

        drawCenteredText(renderer, smallFont_, metadataLine(selected), listCenter,
                         static_cast<int>(height * 0.66f), 180);

        if (!selected.description.empty()) {
            std::string description = selected.description;
            constexpr std::size_t maxChars = 62;
            if (description.size() > maxChars)
                description = description.substr(0, maxChars - 3) + "...";
            drawCenteredText(renderer, smallFont_, description, listCenter,
                             static_cast<int>(height * 0.73f), 125);
        }

        drawCenteredText(renderer, smallFont_,
                         std::to_string(selectedIndex_ + 1) + " / " +
                             std::to_string(games_.size()),
                         listCenter, static_cast<int>(height * 0.82f), 150);
    }

    drawCenteredText(renderer, smallFont_, "UP / DOWN   A SELECT   B / ESC BACK",
                     width / 2, static_cast<int>(height * 0.95f), 100);
}

const Game* GameListView::selectedGame() const
{
    if (games_.empty()) return nullptr;
    return &games_[selectedIndex_];
}

SDL_Texture* GameListView::artworkTexture(SDL_Renderer* renderer, const std::string& path)
{
    if (path.empty()) return nullptr;
    auto found = artworkCache_.find(path);
    if (found != artworkCache_.end()) return found->second;
    SDL_Texture* texture = IMG_LoadTexture(renderer, path.c_str());
    if (!texture) return nullptr;
    artworkCache_[path] = texture;
    return texture;
}

void GameListView::clearArtworkCache()
{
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
    dst.y = bounds.y + (bounds.h - dst.h) / 2;
    SDL_RenderCopy(renderer, texture, nullptr, &dst);
}

std::string GameListView::metadataLine(const Game& game)
{
    std::ostringstream line;
    bool first = true;
    auto append = [&](const std::string& value) {
        if (value.empty()) return;
        if (!first) line << "  |  ";
        line << value;
        first = false;
    };
    append(game.developer);
    append(game.publisher);
    append(game.genre);
    if (!game.players.empty()) append(game.players + " player(s)");
    if (game.releaseDate.size() >= 4) append(game.releaseDate.substr(0, 4));
    if (game.favorite) append("FAVORITE");
    return line.str();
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
