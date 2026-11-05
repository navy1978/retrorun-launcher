#include "UiStyle.h"
#include "ScrollBar.h"
#include "i18n/Messages.h"
#include "GameListView.h"
#include "artwork/VintageCoverAssets.h"
#include "GameListLayout.h"
#include "ListPaging.h"
#include "FramedImage.h"
#include "ThemeAssets.h"
#include "ThemeFont.h"
#include "ControlHints.h"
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
    titleFont_ = TTF_OpenFont(path.c_str(),UiStyle::heading);
    itemFont_ = TTF_OpenFont(path.c_str(),UiStyle::menu);
    smallFont_ = TTF_OpenFont(path.c_str(),UiStyle::secondary);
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
    setSharedContent(system, std::make_shared<const std::vector<Game>>(std::move(games)));
}

const std::vector<Game>& GameListView::games() const
{
    static const std::vector<Game> empty;
    return games_ ? *games_ : empty;
}

void GameListView::setSharedContent(const System* system, std::shared_ptr<const std::vector<Game>> games)
{
    if (system_ == system && games_ == games) return;
    clearArtworkCache();
    system_ = system;
    games_ = std::move(games);
    selectedIndex_ = 0;
    textDirty_ = true;
}

void GameListView::selectIndex(std::size_t index)
{
    selectedIndex_=games().empty()?0:std::min(index,games().size()-1);
    textDirty_=true;
}

void GameListView::previous()
{
    if (games().empty()) return;
    selectedIndex_ = selectedIndex_ == 0 ? games().size() - 1 : selectedIndex_ - 1;
    textDirty_ = true;
}

void GameListView::next()
{
    if (games().empty()) return;
    selectedIndex_ = (selectedIndex_ + 1) % games().size();
    textDirty_ = true;
}

void GameListView::page(int direction,int height)
{
    if(games().empty())return;
    const auto layout=gameListWindow(height,ControlHints::height,itemFont_?TTF_FontHeight(itemFont_):24,
        showMetadata_ && !detailRowsResolver_ && !selectedGame()->description.empty(),
        static_cast<int>(games().size()),static_cast<int>(selectedIndex_));
    selectIndex(pagedListIndex(static_cast<int>(selectedIndex_),static_cast<int>(games().size()),layout.count,direction));
}

namespace {
constexpr Uint8 sectionLabelAlpha = 145;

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
    std::fill(favoriteRows_.begin(),favoriteRows_.end(),false);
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
    const auto color=colors_.text;
    SDL_Surface* surface = wrapWidth > 0
        ? TTF_RenderUTF8_Blended_Wrapped(font, text.c_str(), color, static_cast<Uint32>(wrapWidth))
        : TTF_RenderUTF8_Blended(font, text.c_str(), color);
    if (!surface) return;
    auto& cached = textCache_[slot];
    cached.width = surface->w; cached.height = surface->h;
    cached.texture = SDL_CreateTextureFromSurface(renderer, surface);
    SDL_FreeSurface(surface);
}

void GameListView::cacheMetadata(SDL_Renderer* renderer, const Game& game)
{
    if (!smallFont_) return;
    const DetailRows fields=detailRowsResolver_?detailRowsResolver_(game):DetailRows{{
        {tr("Developer: "),game.developer},
        {tr("Year: "),game.releaseDate.size()>=4 ? game.releaseDate.substr(0,4) : ""},
        {tr("Genre: "),game.genre}
    }};
    for (int i=0;i<3;++i) {
        if (fields[i].second.empty()) continue;
        const std::string line=fields[i].first+fields[i].second;
        int labelWidth=0,unused=0;
        TTF_SizeUTF8(smallFont_,fields[i].first.c_str(),&labelWidth,&unused);
        SDL_Surface* rendered=TTF_RenderUTF8_Blended(smallFont_,line.c_str(),colors_.text);
        if (!rendered) continue;
        SDL_Surface* surface=SDL_ConvertSurfaceFormat(rendered,SDL_PIXELFORMAT_RGBA32,0);
        SDL_FreeSurface(rendered);
        if (!surface) continue;
        for (int y=0;y<surface->h;++y) for (int x=0;x<surface->w;++x) {
            auto* pixel=static_cast<Uint8*>(surface->pixels)+y*surface->pitch+x*4;
            pixel[3]=static_cast<Uint8>(pixel[3]*(x<labelWidth ? sectionLabelAlpha : 200)/255);
        }
        auto& cached=textCache_[6+i];
        cached.width=surface->w; cached.height=surface->h;
        cached.texture=SDL_CreateTextureFromSurface(renderer,surface);
        SDL_FreeSurface(surface);
    }
}

void GameListView::prepareText(SDL_Renderer* renderer, int width, int height)
{
    if (!textDirty_ && width == textWidth_ && height == textHeight_) return;
    clearTextCache();
    textWidth_ = width; textHeight_ = height; textStarted_ = SDL_GetTicks();
    if (!collectionMode_) cacheText(renderer, 0, titleFont_, system_ ?
        (system_->fullName.empty() ? system_->name : system_->fullName) : tr("Games"));
    cacheText(renderer, 14, itemFont_, collectionMode_?tr("NO FAVORITES YET"):tr("NO GAMES FOUND"));
    if(collectionMode_ && games().empty()){
        textCache_.resize(18);
        cacheText(renderer,15,smallFont_,tr("Keep your favorite games here for quick access."));
        cacheText(renderer,16,smallFont_,tr("Open a system and highlight a game."));
        cacheText(renderer,17,smallFont_,tr("Press X, then choose Add to favorites."));
    }
    if (!games().empty()) {
        const auto layout=gameListWindow(height,ControlHints::height,TTF_FontHeight(itemFont_),
            showMetadata_ && !detailRowsResolver_ && !selectedGame()->description.empty(),
            static_cast<int>(games().size()),static_cast<int>(selectedIndex_));
        const int count=layout.count, first=layout.first;
        textCache_.resize(15+count);
        favoriteRows_.resize(count);
        for (int row = 0; row < count; ++row) {
            const auto index = static_cast<std::size_t>(first+row);
            const auto& game=games()[index];
            favoriteRows_[row]=favoriteResolver_?favoriteResolver_(game):game.favorite;
            cacheText(renderer, 15+row, itemFont_, game.name);
        }
        if (showMetadata_) artworkShape_=referenceArtworkSize(renderer);
        const Game& game = games()[selectedIndex_];
        if (showMetadata_) {
            cacheMetadata(renderer, game);
            if(!detailRowsResolver_){
                cacheText(renderer, 9, smallFont_, game.description, std::max(1, width-2*std::max(16, width/32)-ScrollBar::thickness(width)-ScrollBar::gap));
                if (!game.description.empty()) cacheText(renderer, 10, smallFont_, tr("DESCRIPTION"));
            }
        }
        cacheText(renderer, 11, smallFont_, std::to_string(selectedIndex_+1)+" / "+std::to_string(games().size()));
    }
    textDirty_ = false;
}

void GameListView::drawText(SDL_Renderer* renderer, int slot, const SDL_Rect& bounds,
                            bool vertical, bool centered, Uint8 alpha)
{
    const auto& text = textCache_[slot];
    if (!text.texture || bounds.w <= 0 || bounds.h <= 0) return;
    if (vertical ? text.height > bounds.h : text.width > bounds.w) scrollingText_ = true;
    const Uint32 elapsed = SDL_GetTicks()-textStarted_;
    const int contentWidth=vertical?std::max(1,bounds.w-ScrollBar::thickness(textWidth_)-ScrollBar::gap):bounds.w;
    SDL_Rect src{0,0,std::min(text.width,contentWidth),std::min(text.height,bounds.h)};
    if (vertical) src.y = scrollingOffset(text.height-bounds.h, elapsed, 12.0f);
    else src.x = scrollingOffset(text.width-bounds.w, elapsed, 28.0f);
    SDL_Rect dst{bounds.x,bounds.y,src.w,src.h};
    if (centered && text.width <= bounds.w) dst.x += (bounds.w-src.w)/2;
    if (!vertical) dst.y += (bounds.h-src.h)/2;
    SDL_SetTextureAlphaMod(text.texture, alpha);
    SDL_RenderCopy(renderer, text.texture, &src, &dst);
    if(vertical){const int bar=ScrollBar::thickness(textWidth_);ScrollBar::draw(renderer,{bounds.x+bounds.w-bar,bounds.y,bar,bounds.h},text.height,bounds.h,src.y,colors_);}
}

void GameListView::render(SDL_Renderer* renderer, int width, int height)
{
    scrollingText_ = false;
    prepareText(renderer, width, height);
    const int margin = std::max(16, width/32);
    const int fullWidth = width-2*margin;
    drawText(renderer, 0, {margin,36,fullWidth,28}, false, true);
    if (games().empty()) {
        if(collectionMode_){
            const int line=TTF_FontHeight(smallFont_)+12;
            const int top=32+(height-ControlHints::height-32-4*line)/2;
            for(int row=0;row<4;++row)drawText(renderer,14+row,{margin,top+row*line,fullWidth,line},false,true,row?160:255);
        }else drawText(renderer, 14, {margin,height/2-16,fullWidth,32}, false, true, 160);
        return;
    }
    const int top = 72;
    const bool hasDescription=!detailRowsResolver_ && !selectedGame()->description.empty();
    const int artHeight = !hasDescription ? std::max(1,height-top-138) : std::max(1,static_cast<int>(height*0.44f)-28);
    const int artWidth = static_cast<int>(width*0.31f);
    SDL_Rect artBounds{margin,top,artWidth,artHeight};
    const Game& selected = games()[selectedIndex_];
    SDL_Rect displayedArtwork=artBounds;
    if (showMetadata_) {
        SDL_Texture* artwork = selectedTexture(renderer, selected);
        if(!artwork && fallbackPending_){
            // Never flash the retired missing-image illustration while a cached
            // PNG is loading or a genuinely new vintage cover is being composed.
            displayedArtwork=fittedArtworkRect(artBounds,artworkShape_.x,artworkShape_.y);
        }else displayedArtwork=artwork_.draw(renderer, artwork, artBounds, titleFont_, artworkShape_, syntheticArtwork());
    }
    const int listWidth = width-3*margin-artWidth;
    const int listLeft = showMetadata_?margin+artWidth+margin:(width-listWidth)/2;
    const auto layout=gameListWindow(height,ControlHints::height,TTF_FontHeight(itemFont_),
        showMetadata_ && hasDescription,static_cast<int>(games().size()),static_cast<int>(selectedIndex_));
    const int count=layout.count,first=layout.first;
    const int rowWidth=listWidth-(layout.overflow?12:0);
    for (int row = 0; row < count; ++row) {
        const bool selectedRow = static_cast<std::size_t>(first+row) == selectedIndex_;
        const int rowHeight=layout.rowHeight,gap=layout.gap;
        const int y = top+row*(rowHeight+gap);
        SDL_Rect rect{listLeft,y,rowWidth,rowHeight};
        UiStyle::color(renderer,selectedRow?colors_.focus:colors_.row);
        SDL_RenderFillRect(renderer,&rect);
        if (favoriteRows_[row]) {
            if (!favoriteIconAttempted_) {
                favoriteIconAttempted_=true;
                const auto theme=defaultThemeDirectory();
                if (!theme.empty()) favoriteIcon_=loadThemeTexture(renderer,"icons/status/star.png",theme/"icons/status/star.png");
                if (favoriteIcon_) SDL_SetTextureColorMod(favoriteIcon_,colors_.active.r,colors_.active.g,colors_.active.b);
            }
            if (favoriteIcon_) {
                SDL_SetTextureAlphaMod(favoriteIcon_,selectedRow?255:200);
                SDL_Rect icon{listLeft+7,y+4,20,20};
                SDL_RenderCopy(renderer,favoriteIcon_,nullptr,&icon);
            }
        }
        // Reserve a fixed icon gutter; long titles scroll inside their own bounds.
        drawText(renderer, 15+row, {listLeft+32,y,std::max(1,rowWidth-40),rowHeight}, false, false, selectedRow ? 255 : 200);
    }
    if(layout.overflow){
        const int barWidth=std::max(3,width/160);
        SDL_Rect track{listLeft+listWidth-barWidth,layout.top,barWidth,layout.bottom-layout.top};
        const auto& colors=colors_;
        SDL_SetRenderDrawColor(renderer,colors.separator.r,colors.separator.g,colors.separator.b,255);
        SDL_RenderFillRect(renderer,&track);
        SDL_Rect thumb{track.x,layout.thumbTop,barWidth,layout.thumbHeight};
        SDL_SetRenderDrawColor(renderer,colors.text.r,colors.text.g,colors.text.b,200);
        SDL_RenderFillRect(renderer,&thumb);
    }
    if (showMetadata_) {
    int metadataTop = displayedArtwork.y+displayedArtwork.h+8;
    for (int slot=6;slot<=8;++slot) {
        if (!textCache_[slot].texture) continue;
        drawText(renderer,slot,{margin,metadataTop,artWidth,22});
        metadataTop += 24;
    }
    // The full-width description must clear both metadata and the game rows.
    const int descriptionTop = std::max(metadataTop,top+count*(layout.rowHeight+layout.gap)-layout.gap)+8;
    if (hasDescription) {
        drawText(renderer, 10, {margin,descriptionTop,fullWidth,20}, false, false, sectionLabelAlpha);
        SDL_Rect description{margin,descriptionTop+22,fullWidth,height-ControlHints::height-26-(descriptionTop+22)};
        drawText(renderer, 9, description, true, false, 200);
    }
    }
    drawText(renderer, 11, {margin,height-ControlHints::height-22,fullWidth,20}, false, true, 150);
}

SDL_Texture* GameListView::selectedTexture(SDL_Renderer* renderer,const Game& game)
{
    // Selection changes immediately hide the previous texture even before the
    // next update tick; stale worker completions cannot cross this boundary.
    if(game.path!=fallbackPath_ || game.name!=fallbackTitle_ || game.systemId!=fallbackSystem_)return artworkTexture(renderer,game.image);
    if(fallbackTexture_ && !fallbackGenerated_)return fallbackTexture_;
    if(auto* original=artworkTexture(renderer,game.image))return original;
    return fallbackTexture_;
}

bool GameListView::updateArtwork(SDL_Renderer* renderer,Uint32 now)
{
    const auto* game=selectedGame();if(!showMetadata_ || !game)return false;
    bool changed=false;
    if(game->path!=fallbackPath_ || game->name!=fallbackTitle_ || game->systemId!=fallbackSystem_){
        SDL_DestroyTexture(fallbackTexture_);fallbackTexture_=nullptr;fallbackGenerated_=false;
        fallbackPath_=game->path;fallbackTitle_=game->name;fallbackSystem_=game->systemId;fallbackSelection_="selected";fallbackKey_.clear();fallbackPending_=false;
        const auto id=game->systemId.empty()?(artworkSystemResolver_?std::string(artworkSystemResolver_(selectedIndex_)):(system_?system_->name:std::string{})):game->systemId;
        const auto shape=referenceArtworkSize(renderer);artworkShape_=shape;
        fallbackRequest_=vintageCoverRequest(*game,id,shape);
        fallbackTicket_=vintage::worker().request(fallbackRequest_);fallbackPending_=true;fallbackLookupPending_=true;fallbackChecked_=now;
        changed=true;
    }
    if(fallbackPending_){
        const auto lookup=vintage::worker().lookupPending(fallbackTicket_);
        if(lookup!=fallbackLookupPending_){fallbackLookupPending_=lookup;changed=true;}
        vintage::Result result;
        if(vintage::worker().take(fallbackTicket_,result)){
            fallbackPending_=false;
            if(result.originalState==vintage::Result::OriginalState::Missing || result.originalState==vintage::Result::OriginalState::Corrupt){
                auto cached=artworkCache_.find(game->image);if(cached!=artworkCache_.end()){SDL_DestroyTexture(cached->second);artworkCache_.erase(cached);artworkCache_[game->image]=nullptr;}
            }
            if(result.surface && result.key!=fallbackKey_){
                auto* texture=SDL_CreateTextureFromSurface(renderer,result.surface.get());
                if(texture){SDL_DestroyTexture(fallbackTexture_);fallbackTexture_=texture;fallbackGenerated_=result.generated;fallbackKey_=result.key;
                    if(!result.generated){
                        auto cached=artworkCache_.find(game->image);if(cached!=artworkCache_.end()){SDL_DestroyTexture(cached->second);artworkCache_.erase(cached);}
                    }
                    changed=true;
                }
            }
        }
    }else if(now-fallbackChecked_>=2000){
        // File revalidation is performed by the worker. This timer runs from
        // Application::update, never the renderer, and fixes negative caches.
        fallbackChecked_=now;fallbackTicket_=vintage::worker().request(fallbackRequest_,0);fallbackPending_=true;
    }
    return changed;
}

const Game* GameListView::selectedGame() const
{
    if (games().empty()) return nullptr;
    return &games()[selectedIndex_];
}

bool GameListView::selectGame(const std::string& path)
{
    for (std::size_t i = 0; i < games().size(); ++i) {
        if (games()[i].path == path) {
            selectedIndex_ = i;
            textDirty_ = true;
            return true;
        }
    }
    return false;
}

SDL_Point GameListView::referenceArtworkSize(SDL_Renderer* renderer)
{
    const auto group=[&](std::size_t index)->std::string_view {
        if (artworkSystemResolver_) return artworkSystemResolver_(index);
        return system_?std::string_view(system_->name):std::string_view{};
    };
    const std::string id(group(selectedIndex_));
    const auto cached=artworkShapes_.find(id);
    if (cached!=artworkShapes_.end() && cached->second.x>0) return cached->second;
    const auto size=[&](std::size_t index) {
        SDL_Point result{};
        auto* texture=artworkTexture(renderer,games()[index].image);
        if (texture && SDL_QueryTexture(texture,nullptr,nullptr,&result.x,&result.y)==0 && result.x>0 && result.y>0)
            return result;
        return SDL_Point{};
    };
    auto result=size(selectedIndex_);
    if (!result.x && cached==artworkShapes_.end()) {
        // One bounded, lazy reference lookup per system, using only already
        // loaded metadata. The successful texture stays in the normal cache.
        unsigned attempts=0;
        for (std::size_t i=0;i<games().size() && attempts<8;++i) {
            if (i==selectedIndex_ || group(i)!=id || games()[i].image.empty()) continue;
            ++attempts;result=size(i);if (result.x>0) break;
        }
    }
    artworkShapes_[id]=result;
    // With no usable reference at all, a neutral square is preferable to the
    // arbitrary remaining column height. A later valid cover establishes shape.
    return result.x>0?result:SDL_Point{1,1};
}

SDL_Texture* GameListView::artworkTexture(SDL_Renderer* renderer, const std::string& path)
{
    if (path.empty()) return nullptr;
    auto found = artworkCache_.find(path);
    if (found != artworkCache_.end()) return found->second;
    if(artworkCache_.size()>=8){for(auto& entry:artworkCache_)SDL_DestroyTexture(entry.second);artworkCache_.clear();}
    auto* source=readFileImage(path);SDL_Texture* texture=source?SDL_CreateTextureFromSurface(renderer,source):nullptr;SDL_FreeSurface(source);
    // Cache a failed load too; missing artwork must not hit the disk every frame.
    artworkCache_[path] = texture;
    return texture;
}

void GameListView::clearArtworkCache()
{
    SDL_DestroyTexture(fallbackTexture_);fallbackTexture_=nullptr;
    fallbackSelection_.clear();fallbackPath_.clear();fallbackTitle_.clear();fallbackSystem_.clear();fallbackKey_.clear();fallbackPending_=false;fallbackTicket_=0;
    artwork_.clear();
    artworkShapes_.clear(); artworkShape_={1,1};
    SDL_DestroyTexture(favoriteIcon_); favoriteIcon_=nullptr; favoriteIconAttempted_=false;
    clearTextCache();
    for (auto& entry : artworkCache_) SDL_DestroyTexture(entry.second);
    artworkCache_.clear();
}


std::string GameListView::findFontPath() const
{
    if(const auto selected=activeThemeFont();!selected.empty())return selected;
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
