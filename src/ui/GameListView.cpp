#include "GameListView.h"
#include "TextRenderer.h"
#include <filesystem>
#include <sstream>
#include <vector>

GameListView::GameListView()
    : system_(nullptr),
      selectedIndex_(0),
      titleFont_(nullptr),
      itemFont_(nullptr),
      smallFont_(nullptr)
{
}

GameListView::~GameListView()
{
    shutdown();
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

void GameListView::setContent(
    const System* system, std::vector<Game> games)
{
    system_ = system;
    games_ = std::move(games);
    selectedIndex_ = 0;
}

void GameListView::previous()
{
    if (games_.empty()) return;

    selectedIndex_ =
        selectedIndex_ == 0 ? games_.size() - 1 : selectedIndex_ - 1;
}

void GameListView::next()
{
    if (games_.empty()) return;
    selectedIndex_ = (selectedIndex_ + 1) % games_.size();
}

void GameListView::render(
    SDL_Renderer* renderer, int width, int height) const
{
    const std::string title =
        system_
            ? (system_->fullName.empty()
                ? system_->name
                : system_->fullName)
            : "Games";

    drawCenteredText(
        renderer, titleFont_, title,
        width / 2, static_cast<int>(height * 0.09f));

    if (games_.empty()) {
        drawCenteredText(
            renderer, itemFont_, "NO GAMES FOUND",
            width / 2, height / 2, 160);
    } else {
        constexpr int visible = 5;
        const int half = visible / 2;

        for (int row = -half; row <= half; ++row) {
            int index = static_cast<int>(selectedIndex_) + row;

            while (index < 0) {
                index += static_cast<int>(games_.size());
            }

            index %= static_cast<int>(games_.size());

            const bool selected = row == 0;
            std::string label = selected ? ">  " : "   ";
            label += games_[static_cast<std::size_t>(index)].name;
            if (selected) label += "  <";

            drawCenteredText(
                renderer,
                itemFont_,
                label,
                width / 2,
                static_cast<int>(height * 0.25f) +
                    (row + half) * 46,
                selected ? 255 : 105);
        }

        const Game& selected = games_[selectedIndex_];

        drawCenteredText(
            renderer,
            smallFont_,
            metadataLine(selected),
            width / 2,
            static_cast<int>(height * 0.73f),
            180);

        if (!selected.description.empty()) {
            std::string description = selected.description;

            // Keep this step deliberately simple. Proper wrapped text
            // will arrive together with the richer artwork layout.
            constexpr std::size_t maxChars = 90;
            if (description.size() > maxChars) {
                description =
                    description.substr(0, maxChars - 3) + "...";
            }

            drawCenteredText(
                renderer,
                smallFont_,
                description,
                width / 2,
                static_cast<int>(height * 0.79f),
                120);
        }

        drawCenteredText(
            renderer,
            smallFont_,
            std::to_string(selectedIndex_ + 1) + " / " +
                std::to_string(games_.size()),
            width / 2,
            static_cast<int>(height * 0.86f),
            150);
    }

    drawCenteredText(
        renderer,
        smallFont_,
        "UP / DOWN   A SELECT   B / ESC BACK",
        width / 2,
        static_cast<int>(height * 0.95f),
        100);
}

const Game* GameListView::selectedGame() const
{
    if (games_.empty()) return nullptr;
    return &games_[selectedIndex_];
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

    if (!game.players.empty()) {
        append(game.players + " player(s)");
    }

    if (game.releaseDate.size() >= 4) {
        append(game.releaseDate.substr(0, 4));
    }

    if (game.favorite) {
        append("FAVORITE");
    }

    return line.str();
}

std::string GameListView::findFontPath() const
{
    const std::vector<std::string> candidates = {
        "/System/Library/Fonts/Supplemental/Arial.ttf",
        "/System/Library/Fonts/Supplemental/Arial Unicode.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
        "/usr/share/fonts/TTF/DejaVuSans.ttf"
    };

    for (const auto& path : candidates) {
        if (std::filesystem::exists(path)) return path;
    }

    return {};
}



void GameListView::shutdown()
{
    if (titleFont_) {
        TTF_CloseFont(titleFont_);
        titleFont_ = nullptr;
    }
    if (itemFont_) {
        TTF_CloseFont(itemFont_);
        itemFont_ = nullptr;
    }
    if (smallFont_) {
        TTF_CloseFont(smallFont_);
        smallFont_ = nullptr;
    }
}
