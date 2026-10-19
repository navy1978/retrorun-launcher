#include "ui/GameListView.h"
#include <SDL_image.h>
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <vector>

static void require(bool value, const char* message)
{
    if (!value) throw std::runtime_error(message);
}

int main(int argc, char** argv)
{
    try {
        SDL_setenv("SDL_VIDEODRIVER", "dummy", 1);
        require(SDL_Init(SDL_INIT_VIDEO) == 0 && TTF_Init() == 0, "SDL/TTF init failed");
        IMG_Init(IMG_INIT_PNG);
        SDL_Surface* screen = SDL_CreateRGBSurfaceWithFormat(0, 640, 480, 32, SDL_PIXELFORMAT_ARGB8888);
        require(screen != nullptr, "Surface failed");
        SDL_Renderer* renderer = SDL_CreateSoftwareRenderer(screen);
        require(renderer != nullptr, "Renderer failed");
        GameListView view;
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
        auto capture = [&] {
            SDL_SetRenderDrawColor(renderer,18,18,22,255); SDL_RenderClear(renderer);
            view.render(renderer,640,480);
            std::vector<Uint32> pixels(640*480);
            require(SDL_RenderReadPixels(renderer,nullptr,SDL_PIXELFORMAT_ARGB8888,pixels.data(),640*4) == 0, "Readback failed");
            return pixels;
        };
        const auto initial = capture();
        require(view.hasScrollingText(), "Overflowing text did not request animation");
        if (argc > 2) require(IMG_SavePNG(screen,argv[2]) == 0, "Preview save failed");
        SDL_Delay(2600);
        const auto scrolled = capture();
        auto equalRows = [&](int top, int bottom) {
            return std::equal(initial.begin()+640*top, initial.begin()+640*bottom,
                              scrolled.begin()+640*top);
        };
        require(equalRows(0,263), "Scrolling affected header or artwork/list area");
        require(!equalRows(263,285), "Long metadata did not scroll horizontally");
        require(!equalRows(365,426), "Long description did not scroll vertically");
        require(equalRows(426,480), "Description escaped its viewport");
        game.description.clear();
        view.setContent(&system,{game});
        const auto noDescription=capture();
        if (argc>3) require(IMG_SavePNG(screen,argv[3])==0,"No-description preview save failed");
        for (int y=260;y<426;++y) for (int x=238;x<620;++x)
            require(noDescription[y*640+x]==0xff121216u,
                    "Missing description must not leave a heading or narrative below the game list");
        bool metadataVisible=false;
        for (int y=350;y<422;++y) for (int x=20;x<218;++x)
            metadataVisible=metadataVisible || noDescription[y*640+x]!=0xff121216u;
        require(metadataVisible,"Metadata must appear beneath the artwork");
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
        view.setContent(&system, {}); view.render(renderer,640,480);
        view.shutdown(); view.shutdown();
        SDL_DestroyRenderer(renderer); SDL_FreeSurface(screen);
        IMG_Quit(); TTF_Quit(); SDL_Quit();
        std::cout << "Game list scrolling, bounds and resource lifetime passed\n";
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n'; return 1;
    }
}
