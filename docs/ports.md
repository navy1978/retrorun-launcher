# Native ports and PortMaster

Extra > Ports lists top-level `.sh` launchers, using the shared game list,
cover styles and `gamelist.xml` metadata. Existing user artwork has priority.
Manual installs also use local `gameinfo.xml`/`metadata.xml` metadata and cover,
screenshot or logo files in the associated game folder, `assets` or `images`.
Folder association uses the launch-script name or an explicit metadata entry;
artwork belonging to unrelated games in nested catalogs is not picked. PortMaster itself is a management action
under Options, rather than a game. Hidden files, data subdirectories and launchers
resolving outside the selected folder are excluded. No libretro core is involved.

The default folder is `/storage/roms/ports`. Options > Ports folder chooses an
available game storage; `ports.xml` retains the selection. Each installation
must retain the original script and data directory layout. Games requiring
commercial data are not included by RetroRunOS.

The existing session supervisor releases the GUI before execution and restores
Ports and its selected game after exit. Native port sessions use a separate
process group so background input helpers are stopped before the GUI returns.
Games provide their own exit hotkeys; hardware mappings and display orientation
must be verified on each device family.

The OS package pins PortMaster 2026.11.17-0700 and SDL_mixer 2.8.1, adds Python3
and installs a seed on the read-only system. First use creates the writable
manager at `/storage/roms/ports/PortMaster`. The external RetroRunOS platform
adapter updates gamelist metadata without restarting EmulationStation or the
launcher service. Returning through the session supervisor reloads the library.
Manager updates remain writable; integration is reapplied when it restarts.

The system provides `/usr/bin/retroarch` as a compatibility launcher for RetroRun,
without installing RetroArch. It supports `-L/--libretro`, one optional content
file, fullscreen/verbose flags and save/system directory mappings. RetroArch
configuration is never passed directly to RetroRun; only supported directory
keys are translated. Unsupported arguments and separate save/state directories
fail explicitly. Missing content selects RetroRun's `--no-content` protocol;
the core must advertise `RETRO_ENVIRONMENT_SET_SUPPORT_NO_GAME` and accept NULL.
Ports use genuine GNU Bash rather than BusyBox's compatibility applet.

PortMaster catalog availability does not guarantee game compatibility: graphics,
RAM, binary ABI and additional runtimes vary. ARM32 compatibility has not been
added by this change. Use available AArch64 ports for initial verification.
The manager GUI, install/remove/update, device controls and launch/return still
require physical testing before this candidate is accepted.

Known follow-up: menus and on-screen messages in RetroRun FE can appear stretched or disproportionately sized for portrait contentless render targets. This UI coordinate/scale correction is deferred; game-frame orientation is handled separately.
