#include "GameListView.h"
#include "TextRenderer.h"
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <vector>

GameListView::GameListView()
    : system_(nullptr), selectedIndex_(0), titleFont_(nullptr),
      itemFont_(nullptr), smallFont_(nullptr) {}

GameListView::~GameListView()
{
    if (titleFont_) TTF_CloseFont(titleFont_);
    if (itemFont_) TTF_CloseFont(itemFont_);
    if (smallFont_) TTF_CloseFont(smallFont_);
}

bool GameListView::initialize()
{
    const auto path = findFontPath();
    if (path.empty()) return false;
    titleFont_ = TTF_OpenFont(path.c_str(), 32);
    itemFont_ = TTF_OpenFont(path.c_str(), 24);
    smallFont_ = TTF_OpenFont(path.c_str(), 17);
    return titleFont_ && itemFont_ && smallFont_;
}

void GameListView::setContent(const System* system, std::vector<Game> games)
{
    system_ = system;
    games_ = std::move(games);
    selectedIndex_ = 0;
}

void GameListView::previous()
{
    if (games_.empty()) return;
    selectedIndex_ = selectedIndex_ == 0 ? games_.size()-1 : selectedIndex_-1;
}

void GameListView::next()
{
    if (games_.empty()) return;
    selectedIndex_ = (selectedIndex_ + 1) % games_.size();
}

void GameListView::render(SDL_Renderer* r, int w, int h) const
{
    const std::string title = system_
        ? (system_->fullName.empty() ? system_->name : system_->fullName)
        : "Games";
    drawCenteredText(r, titleFont_, title, w/2, static_cast<int>(h*.10f));

    if (games_.empty()) {
        drawCenteredText(r, itemFont_, "NO GAMES FOUND", w/2, h/2, 160);
    } else {
        constexpr int visible = 7;
        const int half = visible / 2;

        for (int row = -half; row <= half; ++row) {
            int idx = static_cast<int>(selectedIndex_) + row;
            while (idx < 0) idx += static_cast<int>(games_.size());
            idx %= static_cast<int>(games_.size());

            const bool selected = row == 0;
            std::string label = selected ? ">  " : "   ";
            label += games_[static_cast<std::size_t>(idx)].name;
            if (selected) label += "  <";

            drawCenteredText(r, itemFont_, label, w/2,
                static_cast<int>(h*.25f) + (row + half) * 46,
                selected ? 255 : 105);
        }

        drawCenteredText(r, smallFont_,
            std::to_string(selectedIndex_ + 1) + " / " + std::to_string(games_.size()),
            w/2, static_cast<int>(h*.84f), 150);
    }

    drawCenteredText(r, smallFont_, "UP / DOWN   A SELECT   B / ESC BACK",
                     w/2, static_cast<int>(h*.94f), 100);
}

const Game* GameListView::selectedGame() const
{
    if (games_.empty()) return nullptr;
    return &games_[selectedIndex_];
}

std::string GameListView::findFontPath() const
{
    const std::vector<std::string> candidates = {
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/System/Library/Fonts/Supplemental/Arial Unicode.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf"
    };
    for (const auto& p : candidates)
        if (std::filesystem::exists(p)) return p;
    return {};
}
