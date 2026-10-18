#include "launch/LauncherSession.h"
#include <fstream>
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
