#include "app/Application.h"
#include <iostream>

int main(int argc, char* argv[])
{
    if (argc < 2) {
        std::cerr
            << "Usage: " << argv[0]
            << " <es_systems.cfg>"
            << std::endl;
        return 1;
    }

    Application app;

    if (!app.initialize(argv[1])) {
        std::cerr
            << "Failed to initialize RetroRun Launcher."
            << std::endl;
        return 1;
    }

    app.run();
    return 0;
}
