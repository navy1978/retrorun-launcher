#pragma once
#include "VintageCover.h"
#include "model/Game.h"
#include "ui/ThemeAssets.h"
#include "ui/ThemeFont.h"
#include "i18n/Messages.h"
#include <algorithm>

// Call on selection, theme/config changes, or once per batch setup. No mutable
// theme lookup happens from the composition thread.
inline vintage::Request vintageCoverRequest(const Game& game,const std::string& system,
                                           SDL_Point shape={1,1}) {
    vintage::Request r;
    r.system=game.systemId.empty()?system:game.systemId;
    r.systemName=game.systemTitle.empty()?r.system:game.systemTitle;
    r.root=game.logicalRoot.empty()?r.system:game.logicalRoot;
    r.relative=game.relativePath.empty()?std::filesystem::path(game.path).filename().generic_string():game.relativePath;
    r.title=vintage::title(game.name,game.path,tr("Unknown game"));
    r.original=game.image;
    r.resources=defaultThemeDirectory()/"no-cover";
    r.font=activeThemeFont();if(r.font.empty())r.font=r.resources/"font.ttf";
    r.logo=themeAsset("icons/systems/"+r.system+".png");
    if(r.logo.empty() && (r.system=="arcade-tate" || r.system=="fbneo-tate"))
        r.logo=themeAsset("icons/systems/"+r.system.substr(0,r.system.size()-5)+".png");
    r.cache=vintage::cacheDirectory();
    r.referenceKnown=shape.x>1 || shape.y>1;
    const double ratio=shape.x>0 && shape.y>0?double(shape.x)/shape.y:1.0;
    r.width=ratio>=1?384:std::max(96,int(384*ratio));
    r.height=ratio<=1?384:std::max(96,int(384/ratio));
    return r;
}
