#include "launch/LauncherSession.h"
#include <fstream>
#include <iomanip>
#include <iostream>
#include <stdexcept>
#include <unistd.h>

int main(int argc, char** argv)
{
    (void)argc;
    const auto root = std::filesystem::temp_directory_path() /
        ("retrorun-selection-" + std::to_string(getpid()));
    try {
        std::filesystem::create_directory(root);
        const auto state = root / "selection";
        const auto config = (root / "systems.cfg").string();
        LauncherSession session(argv[0], config, state);
        if (LauncherSession::readSelection(state, config))
            throw std::runtime_error("Missing checkpoint accepted");
        const LauncherSelection selected{"gb \"quoted\"", "/roms/Tetris ' \\\n.gb"};
        session.saveSelection(selected);
        auto loaded = LauncherSession::readSelection(state, config);
        if (!loaded || loaded->system != selected.system || loaded->rom != selected.rom)
            throw std::runtime_error("Checkpoint did not preserve literal selection");
        if (LauncherSession::readSelection(state, config + "different"))
            throw std::runtime_error("Checkpoint from another config accepted");
        session.saveSelection({"snes", ""});
        loaded = LauncherSession::readSelection(state, config);
        if (!loaded || loaded->system != "snes" || !loaded->rom.empty())
            throw std::runtime_error("Carousel selection not preserved");
        const LauncherSelection favorite{"gb",selected.rom,"favorites"};
        session.saveSelection(favorite);
        loaded=LauncherSession::readSelection(state,config);
        if (!loaded || loaded->section!="favorites" || loaded->rom!=favorite.rom)
            throw std::runtime_error("Favorite origin/ROM did not survive checkpoint");
        LaunchRequest request; request.arguments={"/bin/true","literal --resume-section"};
        auto normal=session.prepare(request,"gb",favorite.rom);
        auto expected=normal;
        expected.insert(expected.begin()+1,{"--resume-section","favorites"});
        if (session.prepare(request,"gb",favorite.rom,"favorites")!=expected)
            throw std::runtime_error("Favorite origin changed emulator arguments");
        const auto restart=session.prepareRestart("gb",favorite.rom,"favorites");
        if (restart.size()!=9 || restart[5]!="--resume-section" || restart[6]!="favorites" || restart[7]!="--state")
            throw std::runtime_error("Restart lost Favorites origin");
        session.saveSelection({"gb",favorite.rom,"activity"});
        loaded=LauncherSession::readSelection(state,config);
        if(!loaded || loaded->section!="activity")throw std::runtime_error("Activity checkpoint lost section");
        const auto recent=session.prepare(request,"gb",favorite.rom,"activity",root/"pending",root/"activity.xml");
        if(recent[1]!="--activity-pending" || recent[4]!="--resume-section" || recent[5]!="activity")throw std::runtime_error("Activity supervisor arguments incorrect");
        const auto activityRestart=session.prepareRestart("gb",favorite.rom,"activity");
        if(activityRestart[6]!="activity")throw std::runtime_error("Restart lost Activity origin");
        session.saveSelection(favorite);
        bool rejected=false;
        try {session.saveSelection({"gb",favorite.rom,"tools"});}catch(const std::exception&){rejected=true;}
        loaded=LauncherSession::readSelection(state,config);
        if (!rejected || !loaded || loaded->section!="favorites")
            throw std::runtime_error("Invalid section damaged checkpoint");
        { std::ofstream out(state); out << "RRLS1\n" << std::quoted(config) << "\n\"gb\"\n\"legacy.gb\"\n"; }
        loaded=LauncherSession::readSelection(state,config);
        if (!loaded || loaded->section!="systems" || loaded->rom!="legacy.gb")
            throw std::runtime_error("Legacy checkpoint is no longer supported");
        { std::ofstream out(state); out << "RRLS2\n" << std::quoted(config) << "\n\"gb\"\n\"rom.gb\"\n\"tools\"\n"; }
        if (LauncherSession::readSelection(state,config))
            throw std::runtime_error("Invalid saved origin accepted");
        std::ofstream(state) << "RRLS1\ntruncated";
        if (LauncherSession::readSelection(state, config))
            throw std::runtime_error("Truncated checkpoint accepted");
        std::filesystem::remove_all(root);
        return 0;
    } catch (const std::exception& error) {
        std::filesystem::remove_all(root);
        std::cerr << error.what() << '\n';
        return 1;
    }
}
