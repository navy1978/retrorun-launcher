#include "ui/GameListView.h"
#include "ui/GameListLayout.h"
#include "ui/ControlHints.h"
#include "ui/UiStyle.h"
#include <SDL_image.h>
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <fstream>
#include <unistd.h>
#include <stdexcept>
#include <vector>

static void require(bool value, const char* message)
{
    if (!value) throw std::runtime_error(message);
}

static bool fixtureArtwork(Uint32 pixel){const int r=(pixel>>16)&255,g=(pixel>>8)&255,b=pixel&255;return g>50 && b>60 && r<b/2 && b>g;}

int main(int argc, char** argv)
{
    try {
        SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
        require(SDL_Init(SDL_INIT_VIDEO) == 0 && TTF_Init() == 0, "SDL/TTF init failed");
        IMG_Init(IMG_INIT_PNG);
        constexpr int wide=1920, tall=1152;
        const auto previousMetrics=activeThemeMetrics();
        activeThemeMetrics()=responsiveThemeMetrics(ThemeMetrics{},wide,tall);
        auto* wideScreen=SDL_CreateRGBSurfaceWithFormat(0,wide,tall,32,SDL_PIXELFORMAT_ARGB8888);
        require(wideScreen,"High-resolution surface failed");
        auto* wideRenderer=SDL_CreateSoftwareRenderer(wideScreen);
        require(wideRenderer,"High-resolution renderer failed");
        GameListView wideView;
        require(wideView.initialize(),"High-resolution fonts failed");
        System emptySystem;
        wideView.setContent(&emptySystem,{});
        wideView.setSectionHeadingVisible(false);
        wideView.setEmptyMessage("No free games installed.","Press A to open the catalog.");
        SDL_SetRenderDrawColor(wideRenderer,0,0,0,255);
        SDL_RenderClear(wideRenderer);
        wideView.render(wideRenderer,wide,tall);
        SDL_RenderPresent(wideRenderer);
        std::vector<int> bands;
        bool inkAbove=false;
        for(int y=tall/2-160;y<tall/2+160;++y){
            const auto* row=reinterpret_cast<const Uint32*>(static_cast<const Uint8*>(wideScreen->pixels)+y*wideScreen->pitch);
            const bool ink=std::any_of(row,row+wide,[](Uint32 pixel){return (pixel&0x00ffffffu)!=0;});
            if(ink && !inkAbove)bands.push_back(0);
            if(ink)++bands.back();
            inkAbove=ink;
        }
        require(bands.size()==2 && bands.front()>32,"High-resolution empty message needs two unclipped text lines");
        wideView.shutdown();
        SDL_DestroyRenderer(wideRenderer); SDL_FreeSurface(wideScreen);
        activeThemeMetrics()=previousMetrics;
        SDL_Surface* screen = SDL_CreateRGBSurfaceWithFormat(0, 640, 480, 32, SDL_PIXELFORMAT_ARGB8888);
        require(screen != nullptr, "Surface failed");
        SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(screen);
        require(renderer != nullptr, "Renderer failed");
        const auto fixtures=std::filesystem::temp_directory_path()/("retrorun-artwork-test-"+std::to_string(getpid()));
        require(std::filesystem::create_directory(fixtures),"Artwork fixture directory exists");
        struct Cleanup { std::filesystem::path path; ~Cleanup(){std::error_code e;std::filesystem::remove_all(path,e);} } cleanup{fixtures};
        auto* cover=SDL_CreateRGBSurfaceWithFormat(0,80,120,32,SDL_PIXELFORMAT_ARGB8888);
        require(cover!=nullptr,"Cover fixture surface failed");
        SDL_FillRect(cover,nullptr,SDL_MapRGBA(cover->format,0,180,210,255));
        require(IMG_SavePNG(cover,(fixtures/"cover.png").c_str())==0,"Cover fixture save failed");
        SDL_FreeSurface(cover);
        { std::ofstream out(fixtures/"corrupt.png",std::ios::binary); out<<"invalid image"; }
        GameListView view;view.setAnimationLevel(AnimationLevel::Off);
        require(view.initialize(), "View font init failed");
        System system; system.name = "gb"; system.fullName = "Game Boy";
        Game game; game.name = "Tetris"; game.path = "/test/Tetris.gb";
        if (argc > 1) game.image = argv[1];
        game.developer = "Studio Pixel Works - Portable Puzzle Research and Development Division";
        game.publisher = "Retro Games Publishing - Portable Entertainment Division";
        game.genre = "Puzzle / Arcade"; game.players = "1-2"; game.releaseDate = "19890614";
        game.rating = 0.87f; game.playCount = 24; game.favorite = true;
        game.description = "DATI DI PROVA. Un rompicapo portatile dal ritmo crescente: ruota e incastra i blocchi per completare le linee prima che la pila raggiunga il bordo superiore. Ogni livello aumenta la velocita e richiede decisioni sempre piu rapide. Pianifica gli spazi, prepara combinazioni di quattro linee e prova a superare il tuo record. Sessioni brevi e immediate si alternano a partite piu lunghe, ideali per mettere alla prova precisione, concentrazione e gestione del rischio.";
        game.description += " " + game.description;
        view.setContent(&system, {game});
        auto capture = [&](bool ready=true) {
            if(ready && view.selectedGame() && !view.selectedGame()->image.empty())for(int wait=0;wait<60 && !view.selectedArtwork(renderer);++wait){view.updateArtwork(renderer,SDL_GetTicks());SDL_Delay(10);}
            view.updatePresentation(renderer,640,480,SDL_GetTicks());
            SDL_SetRenderDrawColor(renderer,18,18,22,255); SDL_RenderClear(renderer);
            view.render(renderer,640,480);
            std::vector<Uint32> pixels(640*480);
            require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4) == 0, "Readback failed");
            return pixels;
        };
        const auto beforeLookup=capture(false);
        const auto artworkBounds=view.artworkBounds(640,480);
        for(int y=artworkBounds.y;y<artworkBounds.y+artworkBounds.h;++y)
            for(int x=artworkBounds.x;x<artworkBounds.x+artworkBounds.w;++x)
            require(beforeLookup[y*640+x]==0xff121216u,"Unresolved artwork flashed the legacy placeholder before the worker started");
        const auto initial = capture();
        require(view.hasScrollingText(), "Overflowing text did not request animation");
        if (argc > 2) require(IMG_SavePNG(screen,argv[2]) == 0, "Preview save failed");
        SDL_Delay(2600);
        const auto scrolled = capture();
        auto equalRows = [&](int top, int bottom) {
            return std::equal(initial.begin()+640*top, initial.begin()+640*bottom,
                              scrolled.begin()+640*top);
        };
        const int descriptionTop=gameListDescriptionTop(480,ControlHints::height);
        const int detailsBottom=gameListDetailsBottom(480,ControlHints::height);
        const int metadataStart=descriptionTop-gameListMetadataHeight()-2;
        require(equalRows(0,metadataStart), "Scrolling affected header or artwork/list area");
        require(!equalRows(metadataStart,descriptionTop), "Long metadata did not scroll horizontally");
        require(!equalRows(descriptionTop,detailsBottom), "Long description did not scroll vertically");
        require(equalRows(detailsBottom,480), "Description escaped its viewport");
        std::vector<Game> describedGames(18,game);
        for(std::size_t i=0;i<describedGames.size();++i)
            describedGames[i].name="Game "+std::to_string(i+1);
        view.setContent(&system,describedGames);
        const auto layered=capture();
        const auto window=gameListWindow(480,ControlHints::height,24,true,18,0);
        const int rowTop=window.top+(window.drawCount-1)*(window.rowHeight+window.gap);
        const auto throughList=layered[(rowTop+4)*640+580];
        const auto throughBackground=layered[(rowTop+4)*640+165];
        require(throughList!=throughBackground,"Description card hides the list underneath");
        if(const char* file=SDL_getenv("RETRORUN_DESCRIPTION_PREVIEW"))
            require(IMG_SavePNG(screen,file)==0,"Description preview save failed");
        game.description.clear();
        view.setContent(&system,{game});
        const auto noDescription=capture();
        if (argc>3) require(IMG_SavePNG(screen,argv[3])==0,"No-description preview save failed");
        const int metadataTop=detailsBottom-gameListMetadataHeight()-2;
        for(int y=260;y<metadataTop;++y)for(int x=300;x<620;++x)
            require(noDescription[y*640+x]==0xff121216u,
                "Missing description must not leave a heading or narrative below the game list");
        bool metadataVisible=false;
        for(int y=metadataTop;y<detailsBottom;++y)for(int x=20;x<218;++x)
            metadataVisible=metadataVisible || noDescription[y*640+x]!=0xff121216u;
        require(metadataVisible,"Metadata card must appear below the artwork");
        const auto* beforeFavorite=view.selectedGame();
        bool favorite=false;
        view.setFavoriteResolver([&](const Game&){return favorite;});
        view.languageChanged(); const auto withoutStar=capture();
        favorite=true; view.languageChanged();
        const auto withStar=capture();
        bool iconVisible=false,goldVisible=false;
        for (int y=72;y<100;++y) for (int x=270;x<302;++x)
            { const auto pixel=withStar[y*640+x];
              iconVisible=iconVisible || pixel!=withoutStar[y*640+x];
              goldVisible=goldVisible || (((pixel>>16)&255)>180 && ((pixel>>8)&255)>130 && (pixel&255)<100); }
        require(iconVisible && goldVisible,"Favorite star must be visible and gold in its reserved gutter");
        require(std::equal(withStar.begin()+640*100,withStar.end(),withoutStar.begin()+640*100),
                "Favorite icon changed content outside the game row");
        require(view.selectedGame()==beforeFavorite,"Favorite toggle lost shared game selection");
        view.clearArtworkCache(); SDL_DestroyRenderer(renderer);
        renderer = SDL_CreateSoftwareRenderer(screen);
        require(renderer != nullptr, "Renderer recreation failed");
        view.render(renderer,640,480);
        game.developer="Nintendo"; game.genre="Puzzle"; game.description.clear();
        view.setContent(&system,{game}); view.render(renderer,640,480);
        require(!view.hasScrollingText(), "Fitting text must allow idle rendering");
        auto shared = std::make_shared<const std::vector<Game>>(std::vector<Game>{game, game});
        view.setSharedContent(&system, shared);
        view.next();
        const Game* selection = view.selectedGame();
        require(selection == &(*shared)[1], "View copied shared metadata");
        view.setSharedContent(&system, shared);
        require(view.selectedGame() == selection, "Reopening same snapshot reset selection");
        shared.reset();
        require(view.selectedGame() == selection, "View did not retain snapshot ownership");
        view.render(renderer,640,480);
        Game detailed=game;detailed.name="Centered game";
        // Older SDL_ttf versions wrap at word boundaries only. Use realistic
        // prose so this checks restored scrolling on every supported version.
        for (int i=0;i<40;++i) detailed.description+="A portable puzzle game with increasingly challenging levels. ";
        view.setContent(&system,{detailed});const auto* selectedBefore=view.selectedGame();
        view.setMetadataVisible(false);const auto simple=capture();
        require(view.selectedGame()==selectedBefore && !view.hasScrollingText(),"Simple list must preserve selection and stop metadata animation");
        const auto selectionFill=UiStyle::selectionFill(defaultThemeColors);
        const Uint32 selectionPixel=0xff000000u|(Uint32(selectionFill.r)<<16)|(Uint32(selectionFill.g)<<8)|selectionFill.b;
        require(simple[75*640+140]==selectionPixel && simple[75*640+500]==selectionPixel,
                "Without metadata the existing game-list panel must be centered");
        for(int y=110;y<480-ControlHints::height-26;++y)for(int x=20;x<620;++x)
            require(simple[y*640+x]==0xff121216u,"Simple list leaked artwork or metadata");
        view.setMetadataVisible(true);capture();
        require(view.selectedGame()==selectedBefore && view.hasScrollingText(),"Metadata mode failed to restore cached content without losing selection");
        const auto originalDescription=view.selectedGame()->description;
        view.setDetailRowsResolver([](const Game&){return GameListView::DetailRows{{{"Last played: ","2026-10-20 12:30"},{"Launches: ","12"},{"",""}}};});
        const auto history=capture();
        require(view.selectedGame()->description==originalDescription,"Activity rows must not overwrite game metadata");
        for(int y=335;y<metadataTop;++y)for(int x=300;x<620;++x)
            require(history[y*640+x]==0xff121216u,"Last Played must hide descriptive metadata and description");
        view.setDetailRowsResolver({});capture();
        // Exercise real texture loading, negative caching and switching through
        // every missing-artwork cause in the existing game/favorites component.
        Game valid=game;valid.name="Valid";valid.image=(fixtures/"cover.png").string();
        Game missing=game;missing.name="Empty path";missing.image.clear();
        Game absent=game;absent.name="Missing file";absent.image=(fixtures/"absent.png").string();
        Game corrupt=game;corrupt.name="Corrupted file";corrupt.image=(fixtures/"corrupt.png").string();
        view.setContent(&system,{valid,missing,absent,corrupt});
        const auto available=capture();
        require(((available[150*640+100]>>16)&255)<100 && ((available[150*640+100]>>8)&255)>=150 && (available[150*640+100]&255)>=180,"Valid artwork was replaced by placeholder");
        view.setAnimationLevel(AnimationLevel::Full);view.setAnimationsEnabled(true);Uint32 reflectionTime=0;
        for(int i=0;i<200 && !view.coverReflectionMoving();++i){reflectionTime+=100;view.updateCoverReflection(reflectionTime,true);}
        require(view.coverReflectionMoving(),"Selected cover never reflected");
        for(int i=0;i<7;++i){reflectionTime+=100;view.updateCoverReflection(reflectionTime,true);}
        const auto reflected=capture();bool glint=false;
        for(std::size_t pixel=0;pixel<available.size();++pixel)if(available[pixel]!=reflected[pixel]){
            const auto area=view.artworkBounds(640,480);
            require(pixel%640>=std::size_t(area.x) && pixel%640<std::size_t(area.x+area.w) &&
                pixel/640>=std::size_t(area.y) && pixel/640<std::size_t(area.y+area.h),
                "Cover reflection changed unrelated UI pixels");glint=true;
        }
        require(glint,"Actual game artwork did not reflect");
        if(const auto* preview=std::getenv("RETRORUN_REFLECTION_PREVIEW"))SDL_SaveBMP(screen,preview);
        view.setAnimationLevel(AnimationLevel::Off);view.setAnimationsEnabled(false);require(capture()==available,"Animation OFF changed cover");
        auto* warmTexture=view.selectedArtwork(renderer);
        view.next();const auto empty=capture(false);
        view.next();const auto badPath=capture(false);
        view.next();const auto badImage=capture(false);
        for (int y=72;y<342;++y) for (int x=20;x<218;++x)
            require(empty[y*640+x]==badPath[y*640+x] && empty[y*640+x]==badImage[y*640+x],
                    "Cold selections must remain clear until asynchronous lookup resolves");
        require(empty[80*640+100]==0xff121216u,"Pending artwork must not flash a missing-cover panel");
        // Cached successful and failed loads must not touch files each frame.
        std::filesystem::remove(fixtures/"cover.png");view.selectIndex(0);
        require(view.selectedArtwork(renderer)==warmTexture,"A warm selection must reuse its texture before a worker update");
        require(capture()==available,"Cached valid artwork was reloaded after deletion");
        auto* replacement=SDL_CreateRGBSurfaceWithFormat(0,240,80,32,SDL_PIXELFORMAT_ARGB8888);
        require(replacement!=nullptr,"Replacement fixture failed");
        SDL_FillRect(replacement,nullptr,SDL_MapRGBA(replacement->format,0,180,210,255));
        require(IMG_SavePNG(replacement,(fixtures/"absent.png").c_str())==0,"Replacement image save failed");
        SDL_FreeSurface(replacement);view.selectIndex(2);
        const auto recovered=capture();require(fixtureArtwork(recovered[80*640+100]),"Selection must invalidate an obsolete negative artwork cache");
        view.clearArtworkCache();const auto landscape=capture();
        require(fixtureArtwork(landscape[80*640+100]),"Explicit refresh did not recover missing artwork");
        const auto landscapeFrame=view.artworkBounds(640,480);
        require(landscape[(landscapeFrame.y+landscapeFrame.h-5)*640+landscapeFrame.x+5]!=0xff121216u,
            "Landscape artwork did not fill the fixed frame");
        bool metadataInk=false;
        for(int y=metadataTop+4;y<detailsBottom-4;++y)for(int x=28;x<218;++x)
            metadataInk|=(landscape[y*640+x]&0xffffff)>0x555555u;
        require(metadataInk,"Metadata must stay in its own strip when artwork changes");
        view.selectIndex(1);const auto beforeCollection=capture();
        view.setCollectionMode();const auto inCollection=capture();
        for (int y=72;y<342;++y) for (int x=20;x<218;++x)
            require(beforeCollection[y*640+x]==inCollection[y*640+x],"Favorites uses a different artwork fallback");

        // Direct component bounds cover shapes not yet exposed by the default
        // theme, including text simplification and extremely small rectangles.
        TTF_Font* placeholderFont=nullptr;
        for (const char* path:{"/System/Library/Fonts/Supplemental/Arial.ttf",
                "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf","/usr/share/fonts/TTF/DejaVuSans.ttf",
                "/usr/share/fonts/liberation/LiberationSans-Regular.ttf"}) {
            placeholderFont=TTF_OpenFont(path,24);if(placeholderFont)break;
        }
        require(placeholderFont!=nullptr,"Placeholder font unavailable");
        FramedImage picture;
        for (const SDL_Rect bounds: {SDL_Rect{7,9,80,140},SDL_Rect{7,9,240,80},SDL_Rect{7,9,100,100},
                SDL_Rect{7,9,160,28},SDL_Rect{7,9,24,24},SDL_Rect{7,9,3,3}}) {
            SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);
            const auto drawn=picture.draw(renderer,nullptr,bounds,placeholderFont);
            require(drawn.x==bounds.x && drawn.y==bounds.y && drawn.w==bounds.w && drawn.h==bounds.h,
                    "Fallback must use the caller's exact artwork rectangle");
            std::vector<Uint32> pixels(640*480);
            require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4)==0,"Placeholder readback failed");
            bool visible=false;
            for (int y=0;y<480;++y) for(int x=0;x<640;++x) {
                const bool inside=x>=bounds.x-2 && x<bounds.x+bounds.w+2 && y>=bounds.y-2 && y<bounds.y+bounds.h+2;
                if (!inside) require(pixels[y*640+x]==0xff121216u,"Placeholder escaped artwork and shared frame bounds");
                else visible=visible || pixels[y*640+x]!=0xff121216u;
            }
            require(visible,"Placeholder failed to render");
        }
        for (const SDL_Point shape:{SDL_Point{120,120},SDL_Point{80,120},SDL_Point{240,80}}) {
            auto* sample=SDL_CreateTexture(renderer,SDL_PIXELFORMAT_ARGB8888,SDL_TEXTUREACCESS_STATIC,shape.x,shape.y);
            require(sample!=nullptr,"Shape fixture texture failed");
            const SDL_Rect bounds{7,9,240,200};
            const auto validRect=picture.draw(renderer,sample,bounds,placeholderFont,shape);
            const auto missingRect=picture.draw(renderer,nullptr,bounds,placeholderFont,shape);
            require(validRect.x==missingRect.x && validRect.y==missingRect.y && validRect.w==missingRect.w && validRect.h==missingRect.h,
                    "Missing cover must have exactly the reference cover's fitted shape");
            SDL_DestroyTexture(sample);
        }
        // Compare legacy Flat pixels, then exercise responsive case/fallback
        // geometry with arbitrary aspect ratios and source resolutions.
        for(const SDL_Point shape:{SDL_Point{40,180},SDL_Point{80,120},SDL_Point{120,120},
                SDL_Point{240,80},SDL_Point{2,3},SDL_Point{2048,1024}}) {
            SDL_Surface* source=SDL_CreateRGBSurfaceWithFormat(0,shape.x,shape.y,32,SDL_PIXELFORMAT_ARGB8888);
            require(source,"Case source allocation failed");SDL_FillRect(source,nullptr,0xff00b4d2);
            SDL_Texture* sample=SDL_CreateTextureFromSurface(renderer,source);SDL_FreeSurface(source);
            require(sample,"Case texture allocation failed");
            const SDL_Rect bounds{20,40,240,200};
            auto pixels=[&]{std::vector<Uint32> out(640*480);require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,out.data(),640*4)==0,"Case readback failed");return out;};
            auto clear=[&]{SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);};
            clear();drawFramedImage(renderer,sample,bounds);const auto legacy=pixels();
            picture.setCoverStyle(CoverStyle::Flat);clear();picture.draw(renderer,sample,bounds,placeholderFont,shape);
            const auto glossyFlat=pixels();require(glossyFlat!=legacy,"Flat gloss was not drawn");
            for(int y=0;y<480;++y)for(int x=0;x<640;++x)if(x<bounds.x || x>=bounds.x+bounds.w || y<bounds.y || y>=bounds.y+bounds.h)require(glossyFlat[y*640+x]==legacy[y*640+x],"Flat gloss or shadow escaped allocation");
            picture.setCoverStyle(CoverStyle::Case);clear();
            const auto visual=picture.draw(renderer,sample,bounds,placeholderFont,shape);const auto casePixels=pixels();
            require(casePixels!=legacy,"Case did not change presentation");
            require(visual.x>=bounds.x && visual.y>=bounds.y && visual.x+visual.w<=bounds.x+bounds.w && visual.y+visual.h<=bounds.y+bounds.h,"Case escaped artwork allocation");
            for(int y=0;y<480;++y)for(int x=0;x<640;++x)
                if(x<bounds.x || x>=bounds.x+bounds.w || y<bounds.y || y>=bounds.y+bounds.h)
                    require(casePixels[y*640+x]==0xff121216,"Case shadow or frame escaped bounds");
            // Cyan is the unmodified artwork; measure its fit through the frame.
            int left=640,right=-1,top=480,bottom=-1;
            for(int y=0;y<480;++y)for(int x=0;x<640;++x)if(fixtureArtwork(casePixels[y*640+x])){left=std::min(left,x);right=std::max(right,x);top=std::min(top,y);bottom=std::max(bottom,y);}
            require(right>=left && bottom>=top,"Case obscured artwork");
            require(std::abs((right-left+1)*static_cast<double>(shape.y)/shape.x-(bottom-top+1))<6,"Case distorted artwork aspect ratio");
            clear();const auto fallback=picture.draw(renderer,nullptr,bounds,placeholderFont,shape);
            require(fallback.x==visual.x && fallback.y==visual.y && fallback.w==visual.w && fallback.h==visual.h,"Case fallback introduced a second sizing algorithm");
            clear();picture.draw(renderer,sample,bounds,placeholderFont,shape);require(pixels()==casePixels,"Cached case rendering changed");
            CoverCaseTheme alternate;alternate.edge={255,0,30,255};alternate.shadow=false;
            picture.setCaseTheme(alternate);clear();picture.draw(renderer,sample,bounds,placeholderFont,shape);
            require(pixels()!=casePixels,"Theme change did not invalidate case atlas");
            picture.setCaseTheme({});picture.setCoverStyle(CoverStyle::Flat);clear();picture.draw(renderer,sample,bounds,placeholderFont,shape);
            require(pixels()==glossyFlat,"Case to Flat failed to restore the same rendering");
            SDL_DestroyTexture(sample);
        }
        auto* previewCover=SDL_CreateRGBSurfaceWithFormat(0,80,120,32,SDL_PIXELFORMAT_ARGB8888);
        require(previewCover,"Preview cover allocation failed");SDL_FillRect(previewCover,nullptr,0xff00b4d2);
        require(IMG_SavePNG(previewCover,(fixtures/"cover.png").c_str())==0,"Preview cover save failed");SDL_FreeSurface(previewCover);
        view.setContent(&system,{valid});view.setCoverStyle(CoverStyle::Case);capture();
        if(const char* directory=SDL_getenv("RETRORUN_PREVIEW_DIR"))
            require(IMG_SavePNG(screen,(std::filesystem::path(directory)/"game-case.png").c_str())==0,"Case preview failed");
        view.setCoverStyle(CoverStyle::Flat);
        // Missing-first selection must find a same-system reference, including
        // mixed-system Favorites, rather than learn the last screen's shape.
        for (const auto shape:{SDL_Point{80,80},SDL_Point{80,120}}) {
            auto* sample=SDL_CreateRGBSurfaceWithFormat(0,shape.x,shape.y,32,SDL_PIXELFORMAT_ARGB8888);
            require(sample!=nullptr,"Reference fixture surface failed");
            SDL_FillRect(sample,nullptr,SDL_MapRGBA(sample->format,0,180,210,255));
            require(IMG_SavePNG(sample,(fixtures/(shape.x==shape.y?"square.png":"portrait.png")).c_str())==0,"Reference fixture save failed");
            SDL_FreeSurface(sample);
        }
        // Independent fixture catalog: no persisted reference from earlier GB artwork.
        missing.logicalRoot="shape-reference-fixture";
        const auto waitReference=[&]{for(int i=0;i<100 && !view.selectedArtwork(renderer);++i){view.updateArtwork(renderer,SDL_GetTicks());SDL_Delay(10);}};
        Game square=valid;square.image=(fixtures/"square.png").string();
        Game portrait=valid;portrait.image=(fixtures/"portrait.png").string();
        view.clearArtworkCache();view.setContent(&system,{missing,square});waitReference();
        const auto firstMissing=capture();
        const auto frame=view.artworkBounds(640,480);
        require(firstMissing[(frame.y+frame.h+1)*640+frame.x]==0xff96969bu,
            "Missing artwork must use the same outer frame");
        view.setCollectionMode();
        view.setArtworkSystemResolver([](std::size_t index)->std::string_view {
            return index==0 || index==2?"gb":"nes";
        });
        portrait.description="Layout must be stable for artwork with different aspect ratios.";
        view.setContent(&system,{missing,missing,square,portrait});
        SDL_Rect frames[2]{};
        for(std::size_t i=0;i<4;++i){
            view.selectIndex(i);waitReference();const auto rendered=capture();
            const auto current=view.artworkBounds(640,480);
            auto& reference=frames[i%2];
            if(i<2)reference=current;
            else require(SDL_RectEquals(&current,&reference),"Cover dimensions changed within the same system");
            require(rendered[(current.y+current.h+1)*640+current.x]==0xff96969bu,
                "Cover frame changed with the image aspect ratio");
        }
        require(frames[0].w==frames[0].h && frames[1].w<frames[1].h,
            "Square and portrait systems must keep different cover proportions");
        picture.setCoverStyle(CoverStyle::Case);
        picture.draw(renderer,nullptr,{7,9,3,3},placeholderFont,{120,120});
        require(picture.draw(renderer,nullptr,{0,0,0,0},placeholderFont).w==0,"Empty artwork area must be ignored");
        picture.clear();TTF_CloseFont(placeholderFont);
        view.setCollectionMode();
        view.selectIndex(999);require(view.selectedIndex()==3,"Collection index must clamp");
        view.setContent(&system, {}); view.selectIndex(999);
        require(!view.selectedGame() && view.selectedIndex()==0,"Empty collection selection failed");
        view.render(renderer,640,480);
        for (const SDL_Point output:{SDL_Point{320,240},SDL_Point{800,480},SDL_Point{1280,720}}) {
            view.clearArtworkCache();SDL_DestroyRenderer(renderer);SDL_FreeSurface(screen);
            screen=SDL_CreateRGBSurfaceWithFormat(0,output.x,output.y,32,SDL_PIXELFORMAT_ARGB8888);
            require(screen!=nullptr,"Resize surface failed");renderer=SDL_CreateSoftwareRenderer(screen);
            require(renderer!=nullptr,"Resize renderer failed");
            view.setCoverStyle(CoverStyle::Case);
            view.setContent(&system,{missing});view.render(renderer,output.x,output.y);
            view.setContent(&system,{absent});view.render(renderer,output.x,output.y);
        }
        // A long library fills every complete visible row; the scrollbar reaches
        // both ends, keeps the selection visible, and does not enter the footer.
        for(const SDL_Point output:{SDL_Point{320,240},SDL_Point{480,320},SDL_Point{640,480},SDL_Point{1280,720}}){
            view.clearArtworkCache();SDL_DestroyRenderer(renderer);SDL_FreeSurface(screen);
            screen=SDL_CreateRGBSurfaceWithFormat(0,output.x,output.y,32,SDL_PIXELFORMAT_ARGB8888);
            require(screen,"List resize surface failed");renderer=SDL_CreateSoftwareRenderer(screen);
            require(renderer,"List resize renderer failed");
            std::vector<Game> many(107);
            for(std::size_t i=0;i<many.size();++i){many[i].name="Game "+std::to_string(i+1);many[i].path="/test/"+std::to_string(i)+".gb";}
            view.setContent(&system,std::move(many));view.setMetadataVisible(false);
            int previousThumb=-1;
            for(int index:{0,53,106}){
                view.selectIndex(index);
                const auto layout=gameListWindow(output.y,ControlHints::height,24,false,107,index);
                require(layout.count>0 && layout.overflow,"Long list has no viewport/overflow indication");
                require(index>=layout.first && index<layout.first+layout.count,"Focused game is outside visible rows");
                require(layout.top+layout.count*(layout.rowHeight+layout.gap)-layout.gap<=layout.bottom,"Game row clips lower content");
                require(layout.top+(layout.count+1)*(layout.rowHeight+layout.gap)-layout.gap>layout.bottom,"List leaves space for another complete row");
                require(layout.thumbTop>=previousThumb,"Scrollbar does not advance with navigation");previousThumb=layout.thumbTop;
                if(index==0)require(layout.thumbTop==layout.top,"Scrollbar does not start at top");
                if(index==106)require(layout.thumbTop+layout.thumbHeight==layout.bottom,"Scrollbar does not reach bottom");
                SDL_SetRenderDrawColor(renderer,18,18,22,255);SDL_RenderClear(renderer);
                view.render(renderer,output.x,output.y);
                std::vector<Uint32> pixels(output.x*output.y);
                require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),output.x*4)==0,"List readback failed");
                for(int y=output.y-ControlHints::height;y<output.y;++y)for(int x=0;x<output.x;++x)
                    require(pixels[y*output.x+x]==0xff121216u,"List/scrollbar entered footer");
                if(const char* folder=SDL_getenv("RETRORUN_LIST_PREVIEW_DIR")){
                    std::filesystem::create_directories(folder);
                    const auto name=std::filesystem::path(folder)/("games-"+std::to_string(output.x)+"-"+std::to_string(index)+".png");
                    require(IMG_SavePNG(screen,name.c_str())==0,"List preview failed");
                }
            }
            const auto shortList=gameListWindow(output.y,ControlHints::height,24,false,2,1);
            require(shortList.count==2 && !shortList.overflow,"Short list has an unnecessary scrollbar");
            if(output.y==480)
                require(gameListWindow(output.y,ControlHints::height,24,false,107,0).count==11,"640x480 should fit eleven rows without the separate counter line");
            const auto described=gameListWindow(output.y,ControlHints::height,24,true,107,0,true,true);
            require(described.drawCount>described.count,"More games must show through the description");
            for(int selected:{0,53,106}){
                const auto window=gameListWindow(output.y,ControlHints::height,24,true,107,selected,true,true);
                const int midpoint=gameListDescriptionTop(output.y,ControlHints::height);
                const int textHeight=gameListDetailsBottom(output.y,ControlHints::height)-midpoint-12;
                require(textHeight==gameListDescriptionLines(output.y)*(UiStyle::secondary+3) &&
                    gameListDescriptionLines(output.y)<=3,"Description exceeded three lines");
                const int selectedBottom=window.top+(selected-window.first)*(window.rowHeight+window.gap)+window.rowHeight;
                require(window.count>0 && selected>=window.first && selectedBottom<=window.bottom,
                    "Selected row reached the description");
            }
        }
        // Page operations use the rendered viewport and clamp on large libraries.
        std::vector<Game> thousand(1000);
        for(auto& item:thousand)item.name="Paging fixture";
        view.setContent(&system,thousand);view.setMetadataVisible(false);
        view.page(1,480);require(view.selectedIndex()==11,"Page must use eleven visible rows");
        view.page(-1,480);require(view.selectedIndex()==0,"Page up did not restore the first row");
        view.page(-1,480);require(view.selectedIndex()==0,"Page up wrapped before the first row");
        view.selectIndex(995);view.page(1,480);require(view.selectedIndex()==999,"Page down did not clamp at the final row");
        view.page(1,480);require(view.selectedIndex()==999,"Page down wrapped after the final row");
        for(auto& item:thousand)item.description="Description reserves rows";
        view.setContent(&system,std::move(thousand));view.setMetadataVisible(true);
        const auto described=gameListWindow(480,ControlHints::height,24,true,1000,0,true,true);
        view.page(1,480);require(view.selectedIndex()==static_cast<std::size_t>(described.count),
            "Description-aware paging must only use unobstructed rows");
        // capture() uses a 640x480 readback buffer; restore that viewport after
        // the resize fixtures before checking the empty collection.
        view.clearArtworkCache();SDL_DestroyRenderer(renderer);SDL_FreeSurface(screen);
        screen=SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888);
        require(screen,"Empty collection surface failed");renderer=SDL_CreateSoftwareRenderer(screen);require(renderer,"Empty collection renderer failed");
        view.setContent(&system,{});view.setCollectionMode();view.setCollectionTitle("FREE GAMES");
        view.setEmptyMessage("No free games found.","Refresh the catalog or change filters.");
        const auto emptyCatalog=capture();
        for(int y=278;y<320;++y)for(int x=20;x<620;++x)require(emptyCatalog[y*640+x]==0xff121216u,"Custom empty collection inherited Favorites instructions");
        view.shutdown(); view.shutdown();
        SDL_DestroyRenderer(renderer); SDL_FreeSurface(screen);
        IMG_Quit(); TTF_Quit(); SDL_Quit();
        std::cout << "Game list scrolling, bounds and resource lifetime passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n'; return 1;
    }
}
