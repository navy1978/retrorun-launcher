#include "launch/GameLauncher.h"
#include "config/ESSystemsParser.h"
#include <csignal>
#include <fstream>
#include <iostream>
#include <stdexcept>
#include <unistd.h>

namespace fs = std::filesystem;
namespace {
void check(bool condition, const char* message)
{
    if (!condition) throw std::runtime_error(message);
}
void put(const fs::path& path, const std::string& value = "fixture")
{
    std::ofstream file(path);
    file << value;
    check(file.good(), "Cannot write fixture");
}
std::string read(const fs::path& path)
{
    std::ifstream file(path);
    return {std::istreambuf_iterator<char>(file), {}};
}
template<class F> void fails(F operation)
{
    bool failed = false;
    try { operation(); } catch (const std::exception&) { failed = true; }
    check(failed, "Expected configuration error");
}
}

int main(int argc, char** argv)
{
    // Real subprocess fixture: record exact argv/cwd without a shell.
    if (argc > 1) {
        if (std::string(argv[1]) == "--signal") { raise(SIGTERM); return 1; }
        if (std::string(argv[1]) == "--exit127") return 127;
        std::ofstream output("capture.txt");
        output << fs::current_path().string() << '\n';
        for (int i = 1; i < argc; ++i) output << argv[i] << '\n';
        return 23;
    }
    const auto root = fs::canonical(fs::temp_directory_path()) /
        ("retrorun-launcher-tests-" + std::to_string(getpid()));
    try {
        fs::create_directories(root / "stable");
        fs::create_directories(root / "updated");
        fs::create_directories(root / "work");
        fs::create_directories(root / "bios");
        put(root / "stable/gambatte_libretro.so");
        put(root / "retro.cfg");
        const std::string filename = "Tetris ' %SYSTEM% $(touch INJECTED);.gb";
        put(root / filename);
        Game game;
        game.path = (root / filename).string();
        System system;
        system.name = "gb";
        system.retroRun = RetroRunConfig{};
        auto& config = *system.retroRun;
        config.executable = fs::absolute(argv[0]).string();
        config.core = "gambatte_libretro.so";
        config.userCores = "updated";
        config.systemCores = "stable";
        config.workingDirectory = "work";
        config.config = "retro.cfg";
        config.saveDirectory = "saves/gb";
        config.systemDirectory = "bios";
        GameLauncher launcher;
        const auto originalDirectory = fs::current_path();
        auto request = launcher.prepare(system, game, root);
        const std::vector<std::string> expected = {
            config.executable, "-c", (root / "retro.cfg").string(),
            "-d", (root / "bios").string(), "-s", (root / "saves/gb").string(),
            (root / "stable/gambatte_libretro.so").string(), game.path};
        check(request.arguments == expected, "Wrong RetroRun CLI");
        check(request.corePath==root/"stable/gambatte_libretro.so" && request.systemDirectory==root/"bios",
              "Firmware preflight must use resolved core and effective -d directory");
        check(fs::is_directory(root / "saves/gb"), "Save directory not created");
        const auto result = launcher.launch(request);
        check(result.exitCode == 23 && result.error.empty(), "Nonzero exit not decoded");
        std::string capture = (root / "work").string() + '\n';
        for (std::size_t i = 1; i < expected.size(); ++i) capture += expected[i] + '\n';
        check(read(root / "work/capture.txt") == capture, "Arguments/cwd changed in child");
        check(fs::current_path() == originalDirectory, "Parent cwd changed");
        check(!fs::exists(root / "work/INJECTED"), "Shell injection");
        config.systemDirectory="missing-bios";
        check(launcher.prepare(system,game,root).systemDirectory==root/"missing-bios",
              "Missing BIOS directory must reach firmware preflight instead of a silent launch error");
        config.systemDirectory="bios";

        put(root / "updated/gambatte_libretro.so");
        request = launcher.prepare(system, game, root);
        check(request.arguments[7] == (root / "updated/gambatte_libretro.so").string(),
              "Updated core did not override stable");
        fs::remove(root / "updated/gambatte_libretro.so");
        fs::create_symlink(root / "absent-target", root / "updated/gambatte_libretro.so");
        fails([&] { launcher.prepare(system, game, root); });
        fs::remove(root / "updated/gambatte_libretro.so");
        config.core = "./stable/gambatte_libretro.so";
        check(launcher.prepare(system, game, root).arguments[7] == expected[7], "Explicit core path");
        config.core = "missing.so";
        fails([&] { launcher.prepare(system, game, root); });
        config.core = "gambatte_libretro.so";
        config.config = "missing.cfg";
        fails([&] { launcher.prepare(system, game, root); });
        config.config = "retro.cfg";
        config.workingDirectory = "missing-directory";
        fails([&] { launcher.prepare(system, game, root); });
        config.workingDirectory = "work";
        config.config.clear();
        config.systemDirectory.clear();
        config.saveDirectory.clear();
        config.workingDirectory.clear();
        config.executable = "sh";
        request = launcher.prepare(system, game, root);
        check(request.systemDirectory==root,"RetroRun default system directory must follow the child working directory");
        check(request.arguments.size() == 3 && request.workingDirectory == root &&
              fs::path(request.arguments.front()).is_absolute(), "PATH/default cwd/optional flags");
        Game missing;
        missing.path = (root / "missing.gb").string();
        fails([&] { launcher.prepare(system, missing, root); });
        config.executable = "./missing-executable";
        fails([&] { launcher.prepare(system, game, root); });

        const std::string self = fs::absolute(argv[0]).string();
        check(launcher.launch({{self, "--signal"}, root}).signal == SIGTERM, "Signal not decoded");
        check(launcher.launch({{self, "--exit127"}, root}).exitCode == 127, "Exit 127 lost");
        check(!launcher.launch({{"/no/such/executable"}, root}).error.empty(), "exec failure lost");
        check(!launcher.launch({{self}, root / "absent"}).error.empty(), "chdir failure lost");
        check(!launcher.launch({}).succeeded(), "Empty request accepted");

        system.retroRun.reset();
        system.command = "printf '%s\\n' %ROM% %SYSTEM% %BASENAME% > legacy.txt";
        request = launcher.prepare(system, game, root);
        request.workingDirectory = root;
        check(launcher.launch(request).succeeded(), "Legacy command failed");
        check(read(root / "legacy.txt") == game.path + "\ngb\n" + fs::path(filename).stem().string() + "\n",
              "Legacy quoting or expansion regressed");
        system.command.clear();
        fails([&] { launcher.prepare(system, game, root); });

        put(root / "systems.xml", "<systemList><system><name>gb</name><path>roms</path>"
            "<command>fallback</command><retrorun><executable>./runtime</executable>"
            "<core>gambatte_libretro.so</core><saveDirectory>saves</saveDirectory>"
            "</retrorun></system></systemList>");
        const auto systems = ESSystemsParser().parse((root / "systems.xml").string());
        check(systems.size() == 1 && systems[0].retroRun.has_value(), "XML launch config missing");
        check(systems[0].retroRun->systemCores == "/system/cores" &&
              systems[0].retroRun->executable == "./runtime" &&
              systems[0].retroRun->saveDirectory == "saves" && systems[0].command == "fallback",
              "XML values/defaults changed");
        fs::remove_all(root);
        std::cout << "GameLauncher tests passed\n";
        return 0;
    } catch (const std::exception& error) {
        std::cerr << error.what() << " (fixtures: " << root << ")\n";
        return 1;
    }
}
