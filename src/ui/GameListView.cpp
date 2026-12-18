#include "UiStyle.h"
#include "ScrollBar.h"
#include "TextMotion.h"
#include "i18n/Messages.h"
#include "GameListView.h"
#include "artwork/VintageCoverAssets.h"
#include "GameListLayout.h"
#include "ListPaging.h"
#include "FramedImage.h"
#include "CoverGloss.h"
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
    heading_.initialize();
    const auto path = findFontPath();
    if (path.empty()) return false;
    titleFont_ = TTF_OpenFont(path.c_str(),UiStyle::heading);
    itemFont_ = TTF_OpenFont(path.c_str(),UiStyle::menu);
    smallFont_ = TTF_OpenFont(path.c_str(),UiStyle::secondary);
    return titleFont_ && itemFont_ && smallFont_;
}

void GameListView::shutdown()
{heading_.shutdown();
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
    currentTexture_.reset();fallbackTexture_=nullptr;fallbackPath_.clear();fallbackPending_=false;presentationVisible_=false;coverPresentation_.clear();motion_.reset();clearTextCache();++coverRevision_;
    system_ = system;
    games_ = std::move(games);
    hasDescriptions_=std::any_of(this->games().begin(),this->games().end(),[](const Game& game){return !game.description.empty();});
    selectedIndex_ = 0;
    coverDirection_=0;
    primeArtworkSelection();
    textDirty_ = true;
}

void GameListView::selectIndex(std::size_t index,int direction)
{
    const auto selected=games().empty()?0:std::min(index,games().size()-1);
    if(selected==selectedIndex_)return;
    coverDirection_=direction?direction:(selected>selectedIndex_?1:-1);
    selectedIndex_=selected;primeArtworkSelection();motion_.selected(SDL_GetTicks());
    textDirty_=true;
}

void GameListView::previous()
{
    if (games().empty()) return;
    selectIndex(selectedIndex_ == 0 ? games().size() - 1 : selectedIndex_ - 1,-1);
}

void GameListView::next()
{
    if (games().empty()) return;
    selectIndex((selectedIndex_ + 1) % games().size(),1);
}

void GameListView::page(int direction,int height)
{
    if(games().empty())return;
    const auto layout=gameListWindow(height,ControlHints::height,itemFont_?TTF_FontHeight(itemFont_):24,
        descriptionLayout(),
        static_cast<int>(games().size()),static_cast<int>(selectedIndex_),sectionHeadingVisible_,showMetadata_,smallFont_?TTF_FontLineSkip(smallFont_):0);
    selectIndex(pagedListIndex(static_cast<int>(selectedIndex_),static_cast<int>(games().size()),layout.count,direction),direction);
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
{heading_.clear();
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
    auto& cached = textCache_[slot];
    if(cached.key==text && cached.font==font && cached.wrap==wrapWidth)return;
    SDL_DestroyTexture(cached.texture);cached={};cached.key=text;cached.font=font;cached.wrap=wrapWidth;
    if (text.empty() || !font) return;
    const SDL_Color color{255,255,255,255};
    SDL_Surface* surface = wrapWidth > 0
        ? TTF_RenderUTF8_Blended_Wrapped(font, text.c_str(), color, static_cast<Uint32>(wrapWidth))
        : TTF_RenderUTF8_Blended(font, text.c_str(), color);
    if (!surface) return;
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
        auto& cached=textCache_[6+i];
        if (fields[i].second.empty()){SDL_DestroyTexture(cached.texture);cached={};continue;}
        const std::string line=fields[i].first+fields[i].second;
        if(cached.key==line && cached.font==smallFont_)continue;
        SDL_DestroyTexture(cached.texture);cached={};cached.key=line;cached.font=smallFont_;
        int labelWidth=0,unused=0;
        TTF_SizeUTF8(smallFont_,fields[i].first.c_str(),&labelWidth,&unused);
        SDL_Surface* rendered=TTF_RenderUTF8_Blended(smallFont_,line.c_str(),SDL_Color{255,255,255,255});
        if (!rendered) continue;
        SDL_Surface* surface=SDL_ConvertSurfaceFormat(rendered,SDL_PIXELFORMAT_RGBA32,0);
        SDL_FreeSurface(rendered);
        if (!surface) continue;
        for (int y=0;y<surface->h;++y) for (int x=0;x<surface->w;++x) {
            auto* pixel=static_cast<Uint8*>(surface->pixels)+y*surface->pitch+x*4;
            pixel[3]=static_cast<Uint8>(pixel[3]*(x<labelWidth ? sectionLabelAlpha : 200)/255);
        }
        cached.width=surface->w; cached.height=surface->h;
        cached.texture=SDL_CreateTextureFromSurface(renderer,surface);
        SDL_FreeSurface(surface);
    }
}

void GameListView::prepareText(SDL_Renderer* renderer, int width, int height)
{
    if (!textDirty_ && width == textWidth_ && height == textHeight_ && textFooterHeight_==ControlHints::height) return;
    textFooterHeight_=ControlHints::height;
    textWidth_ = width; textHeight_ = height; textStarted_ = SDL_GetTicks();
    cacheText(renderer, 14, itemFont_, !emptyTitle_.empty()?emptyTitle_:collectionMode_?tr("NO FAVORITES YET"):tr("NO GAMES FOUND"));
    if(!emptyHelp_.empty() && games().empty()){if(textCache_.size()<16)textCache_.resize(16);cacheText(renderer,15,smallFont_,emptyHelp_);}
    if(collectionMode_ && games().empty() && emptyTitle_.empty()){
        textCache_.resize(18);
        cacheText(renderer,15,smallFont_,tr("Keep your favorite games here for quick access."));
        cacheText(renderer,16,smallFont_,tr("Open a system and highlight a game."));
        cacheText(renderer,17,smallFont_,tr("Press X, then choose Add to favorites."));
    }
    if (!games().empty()) {
        const auto layout=gameListWindow(height,ControlHints::height,TTF_FontHeight(itemFont_),
            descriptionLayout(),
            static_cast<int>(games().size()),static_cast<int>(selectedIndex_),sectionHeadingVisible_,showMetadata_,smallFont_?TTF_FontLineSkip(smallFont_):0);
        const int count=layout.drawCount, first=layout.first;
        for(std::size_t i=15+count;i<textCache_.size();++i)SDL_DestroyTexture(textCache_[i].texture);
        textCache_.resize(15+count);
        favoriteRows_.resize(count);
        for (int row = 0; row < count; ++row) {
            const auto index = static_cast<std::size_t>(first+row);
            const auto& game=games()[index];
            favoriteRows_[row]=favoriteResolver_?favoriteResolver_(game):game.favorite;
            for(int other=row+1;other<count;++other)if(textCache_[15+other].key==game.name){std::swap(textCache_[15+row],textCache_[15+other]);break;}
            cacheText(renderer, 15+row, itemFont_, game.name);
        }
        if (showMetadata_) artworkShape_=referenceArtworkSize(renderer);
        const Game& game = games()[selectedIndex_];
        if (showMetadata_) {
            cacheMetadata(renderer, game);
            if(!detailRowsResolver_){
                cacheText(renderer, 9, smallFont_, game.description, std::max(1, width-2*std::max(16, width/32)-12-ScrollBar::thickness(width)-ScrollBar::gap));
            }
        }
        cacheText(renderer, 11, smallFont_, std::to_string(selectedIndex_+1)+" / "+std::to_string(games().size()));
    }
    textDirty_ = false;
}

void GameListView::drawText(SDL_Renderer* renderer, int slot, const SDL_Rect& bounds,
                            bool vertical, bool centered, Uint8 alpha, bool selected)
{
    const auto& text = textCache_[slot];
    if (!text.texture || bounds.w <= 0 || bounds.h <= 0) return;
    if (vertical ? text.height > bounds.h : text.width > bounds.w) scrollingText_ = true;
    const Uint32 elapsed = SDL_GetTicks()-textStarted_;
    const int contentWidth=vertical?std::max(1,bounds.w-ScrollBar::thickness(textWidth_)-ScrollBar::gap):bounds.w;
    SDL_Rect src{0,0,std::min(text.width,contentWidth),std::min(text.height,bounds.h)};
    if (vertical) src.y = scrollingOffset(text.height-bounds.h, elapsed, 12.0f);
    else src.x = scrollingOffset(text.width-bounds.w, elapsed, 28.0f);
    const int overflow=vertical?text.height-bounds.h:text.width-bounds.w;
    if(overflow>0){
        const double travel=overflow/(vertical?12.0:28.0),phase=std::fmod(elapsed/1000.0,2*travel+4);
        const auto delay=phase<2?static_cast<Uint32>((2-phase)*1000+1):phase>=2+travel && phase<4+travel?static_cast<Uint32>((4+travel-phase)*1000+1):16;
        TextMotion::request(SDL_GetTicks(),delay);
    }
    SDL_Rect dst{bounds.x,bounds.y,src.w,src.h};
    if (centered && text.width <= bounds.w) dst.x += (bounds.w-src.w)/2;
    if (!vertical) dst.y += (bounds.h-src.h)/2;
    const auto ink=selected?UiStyle::selectionInk(colors_):colors_.text;
    SDL_SetTextureColorMod(text.texture,ink.r,ink.g,ink.b);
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
    if(sectionHeadingVisible_)heading_.draw(renderer,width,!collectionTitle_.empty()?collectionTitle_:!collectionMode_?(system_?(system_->fullName.empty()?system_->name:system_->fullName):tr("Games")):"",colors_.text);
    if (games().empty()) {
        if(collectionMode_ && emptyTitle_.empty()){
            const int line=TTF_FontHeight(smallFont_)+12;
            const int top=32+(height-ControlHints::height-32-4*line)/2;
            for(int row=0;row<4;++row)drawText(renderer,14+row,{margin,top+row*line,fullWidth,line},false,true,row?160:255);
        }else {
            const int titleHeight=std::max(32,textCache_[14].height);
            const int helpHeight=emptyHelp_.empty()?0:std::max(32,textCache_[15].height);
            const int gap=helpHeight?std::max(8,activeThemeMetrics().padding/2):0;
            const int top=(height-titleHeight-gap-helpHeight)/2;
            drawText(renderer,14,{margin,top,fullWidth,titleHeight},false,true,160);
            if(helpHeight)
                drawText(renderer,15,{margin,top+titleHeight+gap,fullWidth,helpHeight},false,true,160);
        }
        return;
    }
    const bool hasDescription=!detailRowsResolver_ && !selectedGame()->description.empty();
    const auto artBounds=artworkBounds(width,height);
    const int top=gameListContentTop(height,sectionHeadingVisible_);
    const int artWidth=int(width*.36f);
    const Game& selected = games()[selectedIndex_];
    const auto now=SDL_GetTicks();
    if (showMetadata_) {
        if(!selectedTexture(renderer,selected) && (fallbackPending_ || !artworkSelectionMatches(selected)))coverPresentation_.drawWhileLoading(renderer,artBounds);
        else if(!coverPresentation_.draw(renderer,artBounds,now))
            artwork_.draw(renderer,selectedTexture(renderer,selected),artBounds,titleFont_,artworkShape_,syntheticArtwork(),0,colors_.focus);
    }
    const int listWidth = width-3*margin-(showMetadata_?artWidth:int(width*.31f));
    const int listLeft = showMetadata_?margin+artWidth+margin:(width-listWidth)/2;
    const auto layout=gameListWindow(height,ControlHints::height,TTF_FontHeight(itemFont_),
        descriptionLayout(),static_cast<int>(games().size()),static_cast<int>(selectedIndex_),sectionHeadingVisible_,showMetadata_,smallFont_?TTF_FontLineSkip(smallFont_):0);
    const int count=layout.drawCount,first=layout.first;
    const int rowWidth=listWidth-(layout.overflow?12:0);
    const int selectedRowIndex=static_cast<int>(selectedIndex_)-first;
    motion_.row(float(top+selectedRowIndex*(layout.rowHeight+layout.gap)),first,layout.rowHeight+layout.gap,now);
    for(int row=0;row<count;++row){SDL_Rect rect{listLeft,top+row*(layout.rowHeight+layout.gap),rowWidth,layout.rowHeight};UiStyle::roundedRect(renderer,rect,colors_.row);}
    if(count>0){
        SDL_Rect previous{},area{listLeft,top,rowWidth,layout.count*(layout.rowHeight+layout.gap)-layout.gap},clip=area;
        const bool clipped=SDL_RenderIsClipEnabled(renderer);SDL_RenderGetClipRect(renderer,&previous);if(!clipped || SDL_IntersectRect(&area,&previous,&clip)){
            SDL_RenderSetClipRect(renderer,&clip);SDL_Rect highlight{listLeft,int(std::lround(motion_.position(now))),rowWidth,layout.rowHeight};UiStyle::roundedRect(renderer,highlight,UiStyle::selectionFill(colors_));
            const float sweep=motion_.sweep(now);
            SelectionLight::phase(renderer,highlight,sweep);
            SDL_RenderSetClipRect(renderer,clipped?&previous:nullptr);
        }
        const auto delay=motion_.nextSweep(now);if(delay)TextMotion::request(now,delay);
        if(motion_.rowMoving(now))TextMotion::request(now,16);
    }
    for (int row = 0; row < count; ++row) {
        const bool selectedRow = static_cast<std::size_t>(first+row) == selectedIndex_;
        const int rowHeight=layout.rowHeight,gap=layout.gap;
        const int y = top+row*(rowHeight+gap);
        SDL_Rect rect{listLeft,y,rowWidth,rowHeight};

        if (favoriteRows_[row]) {
            if (favoriteIcon_) {
                SDL_SetTextureAlphaMod(favoriteIcon_,selectedRow?255:200);
                SDL_Rect icon{listLeft+7,y+4,20,20};
                SDL_RenderCopy(renderer,favoriteIcon_,nullptr,&icon);
            }
        }
        // Reserve a fixed icon gutter; long titles scroll inside their own bounds.
        drawText(renderer, 15+row, {listLeft+32,y,std::max(1,rowWidth-40),rowHeight}, false, false, selectedRow ? 255 : 200, selectedRow);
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
    const auto drawPosition=[&](SDL_Rect bounds){
        const auto inner=UiStyle::positionTag(renderer,bounds,colors_);
        drawText(renderer,11,inner,false,true,255);
    };
    const int positionWidth=textCache_[11].width+10;
    if (showMetadata_) {
        const auto alpha=coverPresentation_.metadataAlpha(now);
        const int bottom=descriptionLayout()?gameListDescriptionTop(height,ControlHints::height,smallFont_?TTF_FontLineSkip(smallFont_):0):
            gameListDetailsBottom(height,ControlHints::height);
        const int cardHeight=gameListMetadataHeight();
        const auto inner=UiStyle::detailCard(renderer,{margin,bottom-cardHeight-2,fullWidth,cardHeight},colors_);
        constexpr int gap=8;
        const int badgeWidth=std::min(positionWidth,inner.w/3);
        drawPosition({inner.x,inner.y,badgeWidth,inner.h});
        const int fieldsLeft=inner.x+badgeWidth+gap;
        const int right=inner.x+inner.w;
        if(detailRowsResolver_){
            const int count=std::count_if(textCache_.begin()+6,textCache_.begin()+9,
                [](const auto& entry){return entry.texture!=nullptr;});
            const int cell=std::max(1,(right-fieldsLeft-gap*std::max(0,count-1))/std::max(1,count));
            int x=fieldsLeft;
            for(int slot=6;slot<=8;++slot){
                if(!textCache_[slot].texture)continue;
                drawText(renderer,slot,{x,inner.y,cell,inner.h},false,false,alpha);
                x+=cell+gap;
            }
        }else{
            const bool developer=textCache_[6].texture!=nullptr;
            const bool genre=textCache_[8].texture!=nullptr;
            const bool year=textCache_[7].texture!=nullptr;
            const int yearWidth=year?std::min(6*UiStyle::secondary,std::max(1,(right-fieldsLeft)/3)):0;
            const int textRight=right-yearWidth-(year && (developer || genre)?gap:0);
            const int shared=std::max(1,textRight-fieldsLeft-(developer && genre?gap:0));
            const int developerWidth=developer?(genre?shared*65/100:shared):0;
            if(developer)drawText(renderer,6,{fieldsLeft,inner.y,developerWidth,inner.h},false,false,alpha);
            if(genre)drawText(renderer,8,{fieldsLeft+developerWidth+(developer?gap:0),inner.y,
                shared-developerWidth,inner.h},false,false,alpha);
            if(year){
                const int shown=std::min(yearWidth,textCache_[7].width);
                drawText(renderer,7,{right-shown,inner.y,shown,inner.h},false,false,alpha);
            }
        }
        if(hasDescription){
            const int y=gameListDescriptionTop(height,ControlHints::height,smallFont_?TTF_FontLineSkip(smallFont_):0);
            const SDL_Rect card{margin,y,fullWidth,gameListDetailsBottom(height,ControlHints::height)-y};
            const auto inner=UiStyle::detailCard(renderer,card,colors_,207);
            drawText(renderer,9,inner,true,false,alpha);
        }
    }else{
        const int badgeWidth=std::min(positionWidth,std::max(1,listLeft-margin-6));
        drawPosition({margin,layout.top,badgeWidth,std::max(16,UiStyle::secondary+5)});
    }
}

void GameListView::primeArtworkSelection(){
    const auto* game=selectedGame();
    currentTexture_=game?textures_.find(*game,artworkSystemView()):ArtworkTextureCache::Handle{};
    fallbackTexture_=currentTexture_?currentTexture_->value:nullptr;
    fallbackGenerated_=currentTexture_ && currentTexture_->generated;
    fallbackPath_=game?game->path:std::string{};fallbackTitle_=game?game->name:std::string{};
    fallbackSystem_=artworkSystem();fallbackRequest_.original=game?game->image:std::string{};
    fallbackTicket_=0;fallbackPending_=game!=nullptr;++coverRevision_;pendingCoverFade_=bool(currentTexture_);
}

bool GameListView::artworkSelectionMatches(const Game& game)const {
    return game.path==fallbackPath_ && game.name==fallbackTitle_ &&
        artworkSystemView()==fallbackSystem_ && game.image==fallbackRequest_.original;
}
SDL_Texture* GameListView::selectedTexture(SDL_Renderer*,const Game& game)
{
    return artworkSelectionMatches(game)?fallbackTexture_:nullptr;
}

std::string_view GameListView::artworkSystemView()const{
    const auto* game=selectedGame();if(!game)return {};
    if(!game->systemId.empty())return game->systemId;
    return artworkSystemResolver_?artworkSystemResolver_(selectedIndex_):system_?std::string_view(system_->name):std::string_view{};
}
SDL_Rect GameListView::artworkBounds(int width,int height)const{
    const int top=gameListContentTop(height,sectionHeadingVisible_);
    const int bottom=descriptionLayout()?gameListDescriptionTop(height,ControlHints::height,smallFont_?TTF_FontLineSkip(smallFont_):0):
        gameListDetailsBottom(height,ControlHints::height);
    const SDL_Rect column{std::max(16,width/32),top,int(width*.36f),std::max(1,bottom-top-gameListMetadataHeight()-6)};
    return fittedArtworkRect(column,artworkShape_.x,artworkShape_.y);
}
void GameListView::updatePresentation(SDL_Renderer* renderer,int width,int height,Uint32 now,bool visible){
    if(!visible){if(presentationVisible_)cancelAnimations();return;}
    if(!presentationVisible_){motion_.reset();motion_.selected(now);presentationVisible_=true;}
    prepareText(renderer,width,height);
    if(!favoriteIconAttempted_ && std::find(favoriteRows_.begin(),favoriteRows_.end(),true)!=favoriteRows_.end()){
        favoriteIconAttempted_=true;const auto theme=defaultThemeDirectory();
        if(!theme.empty())favoriteIcon_=loadThemeTexture(renderer,"icons/status/star.png",theme/"icons/status/star.png");
        if(favoriteIcon_)SDL_SetTextureColorMod(favoriteIcon_,colors_.active.r,colors_.active.g,colors_.active.b);
    }
    const auto* game=selectedGame();auto* ready=game?selectedTexture(renderer,*game):nullptr;
    if(showMetadata_ && game && (ready || (artworkSelectionMatches(*game) && !fallbackPending_))){
        coverPresentation_.prepare(renderer,artwork_,ready,syntheticArtwork(),artworkBounds(width,height),
            titleFont_,artworkShape_,coverRevision_,level_,coverDirection_ || (pendingCoverFade_ && motion_.quiet(now)),
            {0,0,0,0},now,coverDirection_);
        pendingCoverFade_=false;
        coverDirection_=0;
    }
}
bool GameListView::updateArtwork(SDL_Renderer* renderer,Uint32 now)
{
    const auto* game=selectedGame();if(!showMetadata_ || !game)return false;
    bool changed=false;
    if(!fallbackTicket_ || !artworkSelectionMatches(*game)){
        currentTexture_=textures_.find(*game,artworkSystemView());fallbackTexture_=currentTexture_?currentTexture_->value:nullptr;fallbackGenerated_=currentTexture_ && currentTexture_->generated;
            fallbackPath_=game->path;fallbackTitle_=game->name;fallbackSystem_=artworkSystem();fallbackKey_=currentTexture_?currentTexture_->key:std::string{};
        fallbackPending_=true;fallbackLookupPending_=false;fallbackChecked_=now;++coverRevision_;pendingCoverFade_=bool(currentTexture_);
        artworkShape_=referenceArtworkSize(renderer);fallbackRequest_=vintageCoverRequest(*game,artworkSystem(),artworkShape_);
        if(!fallbackRequest_.referenceKnown){
            const auto id=artworkSystem();unsigned attempts=0;
            for(std::size_t i=0;i<games().size() && attempts<8;++i){const auto& other=games()[i];const auto group=other.systemId.empty()?(artworkSystemResolver_?std::string(artworkSystemResolver_(i)):system_?system_->name:std::string{}):other.systemId;
                if(i!=selectedIndex_ && group==id && !other.image.empty()){fallbackRequest_.referenceImages.push_back(other.image);++attempts;}}
        }
        fallbackTicket_=vintage::worker().request(fallbackRequest_);changed=true;
    }
    if(fallbackPending_){
        vintage::Result result;
        if(vintage::worker().take(fallbackTicket_,result)){
            fallbackPending_=false;changed=true;
            if(result.surface){
                auto ready=textures_.put(renderer,*game,result,artworkSystemView());
                if(ready && ready!=currentTexture_){currentTexture_=std::move(ready);fallbackTexture_=currentTexture_->value;fallbackGenerated_=currentTexture_->generated;fallbackKey_=currentTexture_->key;
                    ++coverRevision_;pendingCoverFade_=true;changed=true;}
                if(result.referenceKnown){artworkShapes_.emplace(artworkSystem(),result.referenceSize);artworkShape_=referenceArtworkSize(renderer);}
            }
        }
    }else if(!fallbackPending_ && now-fallbackChecked_>=2000){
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
            selectIndex(i);
            return true;
        }
    }
    return false;
}

SDL_Point GameListView::referenceArtworkSize(SDL_Renderer*)
{
    const auto found=artworkShapes_.find(artworkSystem());return found==artworkShapes_.end()?SDL_Point{1,1}:found->second;
}

void GameListView::clearArtworkCache()
{
    currentTexture_.reset();textures_.clear();fallbackTexture_=nullptr;coverPresentation_.clear();motion_.reset();++coverRevision_;
    fallbackSelection_.clear();fallbackPath_.clear();fallbackTitle_.clear();fallbackSystem_.clear();fallbackKey_.clear();fallbackPending_=false;fallbackTicket_=0;
    artwork_.clear();
    artworkShapes_.clear(); artworkShape_={1,1};
    SDL_DestroyTexture(favoriteIcon_); favoriteIcon_=nullptr; favoriteIconAttempted_=false;
    clearTextCache();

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
