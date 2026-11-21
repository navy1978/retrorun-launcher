#include "ui/ShellView.h"
#include "ui/NativeTheme.h"
#include <SDL_image.h>
#include <filesystem>
#include <iostream>
#include <algorithm>
#include <stdexcept>

// Offline design review only: render the real views and theme recoloring at the
// target resolution. No catalog scan, device service, network or installed ROMs.
int main(int argc,char** argv){
    namespace fs=std::filesystem;
    try{
        if(argc<2 || argc>3)throw std::runtime_error("Usage: artwork-style-preview OUTPUT_DIRECTORY [--motion]");
        const bool motion=argc==3 && std::string(argv[2])=="--motion";
        SDL_setenv("SDL_VIDEODRIVER","dummy",1);
        if(SDL_Init(SDL_INIT_VIDEO) || TTF_Init() || !(IMG_Init(IMG_INIT_PNG)&IMG_INIT_PNG))throw std::runtime_error("SDL preview unavailable");
        auto* surface=SDL_CreateRGBSurfaceWithFormat(0,640,480,32,SDL_PIXELFORMAT_ARGB8888);
        auto* renderer=surface?SDL_CreateSoftwareRenderer(surface):nullptr;
        if(!renderer)throw std::runtime_error("Cannot create preview renderer");
        const auto themeRoot=defaultThemeDirectory();
        NativeThemeRepository themes(themeRoot.parent_path(),{});
        unsigned count=0;
        for(const auto* themeId:{"default","neon-blue","neon-green","black-white"}){
            const auto theme=themes.load(themeId);
            activeThemeMetrics()=theme.metrics;
            configureThemeAssets({theme.directory,themeRoot},theme.assets,theme.neon);
            const auto output=fs::path(argv[1])/themeId;fs::create_directories(output);
            ShellView shell;if(!shell.initialize())throw std::runtime_error("Preview fonts unavailable");
            shell.setThemeColors(theme.colors);shell.setArtworkAnimationsEnabled(false);
            auto save=[&](const std::string& name,Navigation::Section section){
                shell.renderNavigation(renderer,640,480,section);
                shell.renderFooter(renderer,640,480,ControlHints::Context::Tools);
                if(IMG_SavePNG(surface,(output/(name+".png")).c_str()))throw std::runtime_error("Cannot save preview");
                ++count;
            };
            auto clear=[&]{const auto c=theme.colors.background;SDL_SetRenderDrawColor(renderer,c.r,c.g,c.b,255);SDL_RenderClear(renderer);};
            for(const std::string section:{"systems","activity"}){
                std::vector<System> entries;
                for(const auto& entry:fs::directory_iterator(themeRoot/section))
                    if(entry.is_directory() && entry.path().filename().string().rfind("storage-sd",0)!=0 && fs::is_regular_file(entry.path()/"console.png")){
                        System system;system.name=entry.path().filename().string();system.fullName=system.name;
                        if(system.name=="auto-lastplayed")system.fullName="Last played";
                        else if(system.name=="auto-retroachievements")system.fullName="RetroAchievements";
                        else if(system.name=="continue-playing")system.fullName="Continue Playing";
                        else if(system.name=="imageviewer")system.fullName="Screenshots";
                        entries.push_back(system);
                    }
                if(section=="systems")for(const char* id:{"arcade-tate","fbneo","fbneo-tate"}){
                    if(std::none_of(entries.begin(),entries.end(),[&](const auto& s){return s.name==id;})){
                        System item;item.name=id;item.fullName=id;entries.push_back(item);
                    }
                }
                std::sort(entries.begin(),entries.end(),[](const auto& a,const auto& b){return a.name<b.name;});
                SystemListView list;list.setThemeColors(theme.colors);
                if(!list.initialize())throw std::runtime_error("List font unavailable");
                if(section=="activity")list.useMenuLabels(themeRoot);
                list.configureConsoleArtwork(themeRoot,section);list.setAnimationsEnabled(false);list.setSystems(&entries);
                list.setGameCount(12);
                for(const auto& entry:entries){
                    list.selectSystem(entry.name);clear();list.render(renderer,640,480);
                    save(section+"-"+entry.name,section=="systems"?Navigation::Section::Systems:Navigation::Section::Activity);
                }
                if(section=="systems"){
                    std::vector<System> cards(2);cards[0].name="storage-sd1";cards[0].fullName="SD1";cards[1].name="storage-sd2";cards[1].fullName="SD2";
                    list.setSystems(&cards);
                    for(const auto& card:cards){list.selectSystem(card.name);clear();list.render(renderer,640,480);save("chooser-"+card.name,Navigation::Section::Systems);}
                }
                list.shutdown();
            }
            for(bool extra:{false,true}){
                const auto section=extra?Navigation::Section::Extra:Navigation::Section::Tools;
                shell.setExtraMode(extra);
                for(int i=0;i<(extra?ShellView::extraCount:ShellView::toolCount);++i){
                    const int id=extra?ShellView::extraOrder[i]:ShellView::toolOrder[i];shell.selectTool(id);
                    clear();shell.renderSection(renderer,640,480,section);save((extra?"xtra-":"tools-")+std::to_string(id),section);
                }
            }
            if(motion){
                struct Example{const char* section;const char* id;const char* profile;};
                for(const auto& example:{Example{"tools","file-manager","files"},Example{"tools","settings","settings"},Example{"tools","about","about"},Example{"tools","free-games","free-games"},Example{"tools","demoscene","demoscene"},Example{"activity","imageviewer","screenshots"},Example{"activity","auto-retroachievements","achievements"}}){
                    ConsoleArtwork artwork;artwork.configure(themeRoot,example.section);artwork.setAnimationsEnabled(true);
                    const SDL_Rect panel{332,85,256,250};clear();artwork.draw(renderer,example.id,panel,theme.colors.focus,theme.colors.active);
                    Uint32 tick=0;artwork.updateAnimation(tick,true);
                    for(int frame=0;frame<5;++frame){
                        const auto target=Uint32(1000*(.22f+3.3f-static_cast<int>(ArtworkAnimator::profile(example.profile))*.17f+(.1f+frame*.2f)*2));
                        while(tick<target){tick=std::min(target,tick+16);artwork.updateAnimation(tick,true);}
                        clear();artwork.draw(renderer,example.id,panel,theme.colors.focus,theme.colors.active);
                        save(std::string("motion-")+example.id+"-"+std::to_string(frame),Navigation::Section::Extra);
                    }
                    artwork.clear();
                }
            }
            shell.shutdown();
        }
        SDL_DestroyRenderer(renderer);SDL_FreeSurface(surface);IMG_Quit();TTF_Quit();SDL_Quit();
        std::cout<<count<<" real-view 640x480 artwork previews saved\n";
    }catch(const std::exception& error){std::cerr<<error.what()<<'\n';return 1;}
}
