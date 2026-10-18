#include "config/ESSystemsParser.h"
#include "launch/GameLauncher.h"
#include <iostream>
#include <stdexcept>

// Opt-in integration test. Uses RetroRun's verified benchmark CLI for a timed,
// non-persistent emulation session; never registered with ordinary CTest.
int main(int argc, char** argv)
{
    if (argc != 3) {
        std::cerr << "Usage: real-retrorun-smoke <systems.cfg> <real ROM>\n";
        return 1;
    }
    try {
        const auto systems = ESSystemsParser().parse(argv[1]);
        if (systems.empty() || !systems.front().retroRun)
            throw std::runtime_error("First system must configure <retrorun>");
        Game game;
        game.path = std::filesystem::absolute(argv[2]).string();
        GameLauncher launcher;
        auto request = launcher.prepare(systems.front(), game,
            std::filesystem::absolute(argv[1]).parent_path());
        request.arguments.insert(request.arguments.begin() + 1,
            {"--benchmark", "3", "--benchmark-warmup", "0"});
        const auto result = launcher.launch(request);
        std::cout << "RetroRun smoke result: exit=" << result.exitCode
                  << " signal=" << result.signal << " error=" << result.error << '\n';
        return result.succeeded() ? 0 : 1;
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
