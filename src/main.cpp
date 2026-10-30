#include "app/Application.h"
#include <iostream>

int main(int argc, char* argv[])
{
    std::optional<LauncherSelection> resume;
    std::filesystem::path state;
    std::optional<std::string> section;
    bool valid = argc >= 2;
    for (int i = 2; valid && i < argc; ++i) {
        const std::string option = argv[i];
        if (option == "--resume" && i + 2 < argc) {
            resume = LauncherSelection{argv[i + 1], argv[i + 2]};
            i += 2;
        } else if (option=="--resume-section" && i+1<argc && !section) {
            section=argv[++i];
            valid=*section=="systems" || *section=="favorites" || *section=="activity" || *section=="continue" || *section=="tests";
        } else if (option == "--state" && i + 1 < argc) {
            state = argv[++i];
        } else valid = false;
    }
    if (!valid) {
        std::cerr
            << "Usage: " << argv[0]
            << " <es_systems.cfg> [--state <selection-file>] [--resume <system> <rom-path>] [--resume-section systems|favorites|activity|continue]"
            << std::endl;
        return 1;
    }

    std::vector<std::string> pending;
    try {
        Application app;
        app.setSession(LauncherSession(argv[0], argv[1], state));
        if (!resume) resume = LauncherSession::readSelection(state, argv[1]);
        if (resume && section) resume->section=*section;
        if (!app.initialize(argv[1])) {
            std::cerr << "Failed to initialize RetroRun Launcher." << std::endl;
            return 1;
        }
        if (resume) app.restoreSelection(resume->system, resume->rom,resume->section);
        app.run();
        pending = app.takePendingSession();
        // app destroys textures/fonts/controller/SDL before replacing this PID.
    } catch (const std::exception& exception) {
        std::cerr << exception.what() << std::endl;
        return 1;
    }
    return pending.empty() ? 0 : LauncherSession::replace(pending);
}
