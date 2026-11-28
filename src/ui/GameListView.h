#pragma once
#include "SectionHeading.h"
#include "model/Game.h"
#include "artwork/VintageCover.h"
#include "FramedImage.h"
#include "SelectionMotion.h"
#include "CoverPresentation.h"
#include "ArtworkTextureCache.h"
#include "model/System.h"
#include <SDL.h>
#include <SDL_ttf.h>
#include <cstddef>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
#include <array>
#include <memory>
#include <functional>

class GameListView
{
public:
    GameListView();
    ~GameListView();

    bool initialize();
    bool updateArtwork(SDL_Renderer* renderer, Uint32 now);
    bool holdArtworkFrame() const { return false; } // Cold artwork never delays input or the current frame.
    void setAnimationLevel(AnimationLevel level){level_=level;artwork_.setAnimationsEnabled(artworkAnimationsRequested_ && level==AnimationLevel::Full);motion_.setLevel(level);coverPresentation_.clear();++coverRevision_;}
    void cancelAnimations(){motion_.reset();coverPresentation_.clear();presentationVisible_=false;}
    void updatePresentation(SDL_Renderer*,int width,int height,Uint32 now,bool visible=true);
    bool motionActive(Uint32 now)const{return motion_.rowMoving(now) || motion_.sweep(now)>=0 || coverPresentation_.active(now);}
    std::size_t artworkBytes()const{return textures_.bytes()+coverPresentation_.bytes();}
    void setEmptyMessage(std::string title,std::string help){emptyTitle_=std::move(title);emptyHelp_=std::move(help);clearTextCache();}
    bool syntheticArtwork() const { return fallbackGenerated_ && fallbackTexture_; }
    void reloadThemeFonts(){if(itemFont_){shutdown();initialize();}}
    void setThemeColors(const ThemeColors& colors){colors_=colors;coverPresentation_.setAccent(colors.focus);clearArtworkCache();}
    void setFavoriteResolver(std::function<bool(const Game&)> resolver) { favoriteResolver_=std::move(resolver); }
    void setArtworkFrameRatio(SDL_Point ratio) { artworkFrameRatio_=ratio;coverPresentation_.clear();++coverRevision_; }
    void setArtworkSystemResolver(std::function<std::string_view(std::size_t)> resolver) { artworkSystemResolver_=std::move(resolver); }
    void setMetadataVisible(bool visible) { if (showMetadata_!=visible) { showMetadata_=visible; clearArtworkCache(); } }
    void setAnimationsEnabled(bool enabled){artworkAnimationsRequested_=enabled;artwork_.setAnimationsEnabled(enabled && level_==AnimationLevel::Full);}
    bool updateCoverReflection(Uint32 now,bool visible){
        const auto* game=selectedGame();const std::string_view selection=game?std::string_view(game->path):std::string_view{};
        if(selection!=std::string_view(reflectionSelection_)){reflectionSelection_=selection;artwork_.resetReflection();}
        return artwork_.updateReflection(now,visible && game);
    }
    bool coverReflectionMoving()const{return artwork_.reflectionMoving();}
    void setCoverStyle(CoverStyle style) { artwork_.setCoverStyle(style);coverPresentation_.clear();++coverRevision_; }
    void setCollectionMode() { collectionMode_=true; }
    SDL_Rect artworkBounds(int width,int height)const;
    void setSectionHeadingVisible(bool visible){sectionHeadingVisible_=visible;clearTextCache();coverPresentation_.clear();++coverRevision_;}
    void setCollectionTitle(std::string title) { collectionTitle_=std::move(title);clearTextCache(); }
    using DetailRows=std::array<std::pair<std::string,std::string>,3>;
    void setDetailRowsResolver(std::function<DetailRows(const Game&)> resolver){detailRowsResolver_=std::move(resolver);textDirty_=true;}
    std::size_t selectedIndex() const { return selectedIndex_; }
    void selectIndex(std::size_t index);
    void shutdown();
    void setContent(const System* system, std::vector<Game> games);
    void setSharedContent(const System* system, std::shared_ptr<const std::vector<Game>> games);
    void previous();
    void next();
    void page(int direction,int height);
    void render(SDL_Renderer* renderer, int width, int height);
    const Game* selectedGame() const;
    SDL_Texture* selectedArtwork(SDL_Renderer* renderer) { const auto* game=selectedGame();return game?selectedTexture(renderer,*game):nullptr; }
    SDL_Point artworkReferenceSize() const { return artworkShape_; }
    const System* system() const { return system_; }
    bool selectGame(const std::string& path);
    // Textures belong to the renderer. Metadata, fonts and selection survive.
    void clearArtworkCache();
    void languageChanged() { clearTextCache(); artwork_.clear();coverPresentation_.clear();++coverRevision_; }
    bool hasScrollingText() const { return scrollingText_; }

private:
    SectionHeading heading_;
    std::string emptyTitle_,emptyHelp_;
    void primeArtworkSelection();
    bool artworkSelectionMatches(const Game&)const;
    SDL_Texture* selectedTexture(SDL_Renderer*, const Game&);
    std::string findFontPath() const;
    std::string fallbackSelection_, fallbackKey_, fallbackPath_, fallbackTitle_, fallbackSystem_;
    SDL_Texture* fallbackTexture_=nullptr;
    bool fallbackGenerated_=false, fallbackPending_=false, fallbackLookupPending_=false;
    std::uint64_t fallbackTicket_=0;
    Uint32 fallbackChecked_=0;
    vintage::Request fallbackRequest_;
    struct TextTexture { SDL_Texture* texture = nullptr; int width = 0, height = 0; std::string key;TTF_Font* font=nullptr;int wrap=0; };
    void clearTextCache();
    void prepareText(SDL_Renderer* renderer, int width, int height);
    void cacheMetadata(SDL_Renderer* renderer, const Game& game);
    void cacheText(SDL_Renderer* renderer, int slot, TTF_Font* font,
                   const std::string& text, int wrapWidth = 0);
    void drawText(SDL_Renderer* renderer, int slot, const SDL_Rect& bounds,
                  bool vertical = false, bool centered = false, Uint8 alpha = 255, bool selected = false);
    SDL_Point referenceArtworkSize(SDL_Renderer* renderer);

    std::string_view artworkSystemView()const;
    std::string artworkSystem()const{return std::string(artworkSystemView());}

    ThemeColors colors_=defaultThemeColors;
    std::function<bool(const Game&)> favoriteResolver_;
    std::function<DetailRows(const Game&)> detailRowsResolver_;
    std::string collectionTitle_;
    bool sectionHeadingVisible_=true;
    bool collectionMode_=false;
    bool showMetadata_=true;
    bool hasDescriptions_=false;
    bool descriptionLayout() const {return showMetadata_ && !detailRowsResolver_ && hasDescriptions_;}
    SDL_Texture* favoriteIcon_=nullptr;
    bool favoriteIconAttempted_=false;
    std::vector<bool> favoriteRows_;
    const System* system_;
    const std::vector<Game>& games() const;
    std::shared_ptr<const std::vector<Game>> games_;
    std::size_t selectedIndex_;

    TTF_Font* titleFont_;
    TTF_Font* itemFont_;
    TTF_Font* smallFont_;
    ArtworkTextureCache textures_;ArtworkTextureCache::Handle currentTexture_;
    SelectionMotion motion_;CoverPresentation coverPresentation_;
    AnimationLevel level_=AnimationLevel::Full;bool artworkAnimationsRequested_=false;
    std::uint64_t coverRevision_=1;bool pendingCoverFade_=false,presentationVisible_=false;

    FramedImage artwork_{true};
    std::string reflectionSelection_;
    std::function<std::string_view(std::size_t)> artworkSystemResolver_;
    std::unordered_map<std::string,SDL_Point> artworkShapes_;
    SDL_Point artworkShape_{1,1};
    SDL_Point artworkFrameRatio_{};
    // Fixed metadata slots followed by only the currently visible game rows.
    std::vector<TextTexture> textCache_=std::vector<TextTexture>(15);
    int textWidth_ = 0, textHeight_ = 0;
    bool textDirty_ = true;
    bool scrollingText_ = false;
    Uint32 textStarted_ = 0;
};
