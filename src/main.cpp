#include "app/Application.h"

#include <iostream>

int main(int argc, char* argv[])
{
    Application app;

    if (!app.initialize()) {
        std::cerr << "Failed to initialize RetroRun Launcher." << std::endl;
        return 1;
    }

    app.run();

    return 0;
}
