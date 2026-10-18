#include "OptionsMenu.h"
#include <algorithm>
#include <filesystem>
#include <iostream>

namespace {
constexpr const char* labels[] = {
    "OPZIONI", "Torna al launcher", "Riavvia launcher", "Riavvia sistema", "Spegni console",
    "RIAVVIARE IL LAUNCHER?", "RIAVVIARE IL SISTEMA?", "SPEGNERE LA CONSOLE?",
    "Annulla", "Conferma", "A / INVIO: seleziona     B / ESC: indietro",
    "Operazione in corso...", "Operazione non disponibile", "B / ESC: indietro"
};
}

void OptionsMenu::open() { page_ = Page::Options; selected_ = 0; pending_ = Request::None; }
void OptionsMenu::close() { if (page_ != Page::Stopping) page_ = Page::Closed; }

OptionsMenu::Request OptionsMenu::handle(Action action)
{
    if (!isOpen() || page_ == Page::Stopping) return Request::None;
    if (action == Action::Back) {
        if (page_ == Page::Options) close();
        else { page_ = Page::Options; selected_ = 0; }
    } else if (page_ == Page::Error) {
        if (action == Action::Accept) { page_ = Page::Options; selected_ = 0; }
    } else if (action == Action::Up || action == Action::Down) {
        const int rows = page_ == Page::Options ? 4 : 2;
        selected_ = (selected_ + (action == Action::Up ? rows-1 : 1)) % rows;
    } else if (action == Action::Accept) {
        if (selected_ == 0) {
            if (page_ == Page::Options) close();
            else { page_ = Page::Options; selected_ = 0; }
        } else if (page_ == Page::Options) {
            pending_ = static_cast<Request>(selected_);
            page_ = Page::Confirm;
            selected_ = 0; // Cancel is always selected when entering confirmation.
        } else if (page_ == Page::Confirm) {
            page_ = Page::Stopping;
            return pending_;
        }
    }
    return Request::None;
}

void OptionsMenu::text(SDL_Renderer* renderer, int label, int x, int y, int maxWidth)
{
    if (!font_) return;
    auto& texture = textures_[label];
    if (!texture) {
        SDL_Surface* surface = TTF_RenderUTF8_Blended(font_, labels[label], SDL_Color{240,240,240,255});
        if (!surface) return;
        texture = SDL_CreateTextureFromSurface(renderer, surface);
        SDL_FreeSurface(surface);
        if (!texture) return;
    }
    int w = 0, h = 0;
    SDL_QueryTexture(texture, nullptr, nullptr, &w, &h);
    if (w <= 0 || h <= 0) return;
    const float scale = std::min(1.0f, static_cast<float>(maxWidth) / w);
    SDL_Rect dest{0, 0, static_cast<int>(w*scale), static_cast<int>(h*scale)};
    dest.x = x-dest.w/2; dest.y = y-dest.h/2;
    SDL_RenderCopy(renderer, texture, nullptr, &dest);
}

void OptionsMenu::render(SDL_Renderer* renderer, int width, int height)
{
    if (!fontAttempted_) {
        fontAttempted_ = true;
        for (const char* path : {
                "/System/Library/Fonts/Supplemental/Arial.ttf",
                "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf",
                "/usr/share/fonts/TTF/DejaVuSans.ttf",
                "/usr/share/fonts/liberation/LiberationSans-Regular.ttf"}) {
            if (std::filesystem::exists(path)) font_ = TTF_OpenFont(path, 24);
            if (font_) break;
        }
        if (!font_) std::cerr << "Cannot load options menu font: " << TTF_GetError() << std::endl;
    }
    const int panelWidth = std::max(1, std::min(480, width-32));
    if (page_ == Page::Stopping || page_ == Page::Error) {
        text(renderer, page_ == Page::Stopping ? 11 : 12, width/2, height/2, panelWidth-24);
        if (page_ == Page::Error) text(renderer, 13, width/2, height*3/4, panelWidth-24);
        return;
    }
    text(renderer, page_ == Page::Options ? 0 : 4+static_cast<int>(pending_), width/2, height/5, panelWidth-24);
    const int rowHeight = std::min(48, height/10);
    const int rows = page_ == Page::Options ? 4 : 2;
    for (int row = 0; row < rows; ++row) {
        SDL_Rect rect{(width-panelWidth)/2, height*3/10+row*(rowHeight+10), panelWidth, rowHeight};
        if (row == selected_) SDL_SetRenderDrawColor(renderer, 195, 0, 25, 255);
        else SDL_SetRenderDrawColor(renderer, 30, 30, 30, 255);
        SDL_RenderFillRect(renderer, &rect);
        const int label = (page_ == Page::Options ? 1 : 8) + row;
        text(renderer, label, width/2, rect.y+rect.h/2, panelWidth-24);
    }
    text(renderer, 10, width/2, height*9/10, panelWidth-24);
}

void OptionsMenu::clearTextures()
{
    for (auto& texture : textures_) { SDL_DestroyTexture(texture); texture = nullptr; }
}

void OptionsMenu::shutdown()
{
    clearTextures();
    if (font_) { TTF_CloseFont(font_); font_ = nullptr; }
    fontAttempted_ = false;
}
