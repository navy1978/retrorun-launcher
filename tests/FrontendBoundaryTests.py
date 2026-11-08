"""Build ownership and ELF boundaries, not a duplicated behavioral model."""
from pathlib import Path
import subprocess, sys, unittest
SOURCE=Path(sys.argv.pop(1)); GUI=Path(sys.argv.pop(1)); BACKEND=Path(sys.argv.pop(1))
class Boundaries(unittest.TestCase):
    def test_gui_owns_no_backend_implementation(self):
        cmake=(SOURCE/'CMakeLists.txt').read_text()
        sources=cmake.split('add_executable(retrorun-launcher\n',1)[1].split('\n)',1)[0]
        for name in ('LauncherSettings.cpp','FavoriteStore.cpp','RecentGames.cpp','GameLibrary.cpp',
                     'GameLauncher.cpp','FirmwareCheck.cpp','LaunchPreparation.cpp','RomScanner.cpp',
                     'SystemInfo.cpp','MediaPlayer.cpp','M3UParser.cpp','EpgBackend.cpp'):
            self.assertNotIn(name,sources)
        for file in (SOURCE/'src/app').glob('*.cpp'):
            text=file.read_text()
            self.assertNotIn('RecentGames::stage(',text)
            self.assertNotIn('std::filesystem::rename(',text)
    @unittest.skipUnless(sys.platform.startswith('linux'),'ELF check')
    def test_elf_backend_is_sdl_free_and_gui_imports_policy(self):
        deps=subprocess.check_output(['readelf','-d',str(BACKEND)],text=True)
        for name in ('libSDL','libcurl','libavcodec','libmpv'):
            self.assertNotIn(name,deps)
        gui=subprocess.check_output(['nm','-C','--defined-only',str(GUI)],text=True)
        for name in ('LauncherSettings::save(', 'FavoriteStore::toggle(', 'GameLibrary::games(',
                     'GameLauncher::prepare(', 'RecentGames::stage(', 'media::MpvExternalPlayer::play(',
                     'media::EpgMatcher::', 'media::parseXmltv('):
            self.assertNotIn(name,gui)
        backend=subprocess.check_output(['nm','-C','--defined-only',str(BACKEND)],text=True)
        for name in ('media::parseM3U(', 'media::EpgMatcher::', 'media::parseXmltv('):
            self.assertNotIn(name,backend)
        gui_deps=subprocess.check_output(['readelf','-d',str(GUI)],text=True)
        self.assertIn('libretrorun-frontend-backend.so.4',gui_deps)
        self.assertNotIn('libretrorun-frontend-backend.so.1]',gui_deps)
        self.assertNotIn('libretrorun-frontend-backend.so.2]',gui_deps)
if __name__=='__main__':unittest.main()
