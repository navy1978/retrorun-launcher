# RetroRun configuration by system and game

The X context menu exposes **Advanced options** for a system or game, including
games in Favorites and Activity. The hierarchy is per setting:

1. An explicit game override, identified by system ID and normalized full ROM path.
2. An explicit system override.
3. An explicit core override.
4. An explicit general override.
5. The configured base RetroRun file.
6. RetroRun's own default when the base file does not specify a value.

Only explicit choices are stored, never a complete copy of the system's settings
for each ROM. An explicit value remains pinned even if it currently equals the
inherited value. Choosing **Auto (system)** or **Auto (global)**
removes that setting's override. It then follows subsequent parent changes.
Resetting the entire scope requires confirmation. Resetting a system does not
erase game overrides; resetting a game does not change system settings.

Labels and values are separate columns. Red is focus; the option picker's gold
check is the saved choice, independently of focus. In the configuration overview,
inherited values are muted and explicit positive/configured values use gold.
OFF remains muted without an enabled check. The overview shows **Auto** for an
inherited value, as in AmberELEC; this does not imply that the config file contains
the literal value `auto`. Explicit aspect-ratio automation is **Auto (core)**;
automatic Tate orientation is **Auto (orientation)**. These values remain
independent of inheriting a setting. Saving is applied only after a
successful backend response. Back restores the calling context and list state.

## Autonomous service

`retrorun-core-manager` owns compatibility, preferences, validation and merging.
It builds independently from `components/core-manager`, links pugixml/libc/C++,
and has no SDL, UI, font or artwork dependencies. There is no resident daemon.
The launcher uses a bounded, shell-free IPC client only on explicit menu actions
and game launch, with a two-second deadline and 128 KiB response limit. The GUI
does not parse, merge or write RetroRun profiles.

Preferences live in `retrorun-profiles.xml` beside `es_systems.cfg`. The versioned XML contains
system/game, core and global nodes, optional core/source attributes and sparse setting children.
The service locks modifications and writes a mode-0600 temporary file, fsyncs,
then atomically replaces the preferences. Invalid/oversized files are rejected;
they are not silently reset. ROMs, favorites, metadata, artwork and statistics
are separate and are not changed by these operations.

At launch the service resolves the effective core and configuration. If runtime
overrides exist, it atomically produces one bounded mode-0600
`runtime-retrorun.cfg` beside preferences. It preserves the complete base text
(including unrelated core options) and appends the effective overrides. This
uses RetroRun's own parser and last-definition-wins semantics. Unchanged derived
content is not rewritten. With no overrides and managed persistence disabled, the original base file is used.
The launcher passes the returned path through the existing `-c` argument. This
single derived slot follows the existing single-supervised-game architecture;
parallel external launches are outside this contract.

The parser is copied unmodified from the OS-pinned RetroRun revision; provenance
and SHA-256 hashes are in `components/core-manager/runtime-config/README.md`.
Without managed persistence, changing values inside RetroRun's in-game menu
may change the supplied file; derived-file edits are not imported back into
launcher preferences. The optional managed mode below saves through the service.

## Supported settings

Initial common settings verified against the pinned RetroRun configuration code:

- Aspect ratio, pixel perfect, FPS counter.
- Automatic state save and state load.
- Analog-to-digital mapping, swapped triggers/sticks, Tate mode, mouse speed.
- Audio buffer, stable audio buffer, declared frame-rate behavior.

Unknown internal defaults are not invented: the service retains an empty value
and runtime origin while the UI displays **Auto**. A known aspect-ratio default
is reported as core-provided automation, matching the pinned runtime's `0.0f`.
The GO2 image does not expose SDL-only renderer/filter/shader controls.

## Core-specific options

Advanced options → **Core options** displays values reported by the actual core
build. The GUI never loads a core library. A developer-only, isolated
`retrorun-core-options-probe` captures libretro version-1/legacy declarations using
`retro_set_environment`, matching the pinned frontend. It does not call
`retro_init`, load content/BIOS, create a renderer or run frames. An alarm bounds
the probe to three seconds; output is written only after metadata is captured.
This tool is excluded from normal image builds and is intended for trusted
system cores, not arbitrary third-party downloads.

The service reads a bounded catalog from `core-options/<core filename>.xml`
beside its executable; `<retrorun><coreOptions>` may specify another catalog
directory in the systems configuration. Core identity, size and modification
timestamp must match. This is a freshness check, not a cryptographic signature.
No core is opened or decoded by the service during menus or launches. Catalogs
must be regenerated when packaging different core binaries.

Core options use the same per-key system/game precedence, but their sparse
preferences additionally identify the core filename. Switching cores retains
inactive preferences without applying them to another core. A changed core with
stale/missing metadata cannot silently receive old overrides: listing warns and
allows scope reset; launch fails with an on-screen error until the override is
removed or compatible metadata supplied. Only declared option values may be
chosen. Some shipped cores report a default absent from the selectable list;
that real default is preserved for inheritance without inventing an extra choice.

The first RG351MP audit captured 317 declarations across eight installed cores:
Flycast2022, Gambatte, Genesis Plus GX, mGBA, PCSX-ReARMed, PicoDrive, Snes9x2010
and Stella, without initializing or loading content. FCEUmm registers options in
its post-ROM-load callback. A subsequent isolated developer capture added its
44 common options using original synthetic mapper-0 test content: all nine
installed cores now have catalogs (361 declarations). No user game or BIOS was
used, and no emulated frame was run. Game-dependent DIP switches are not claimed
as common NES options. Descriptions remain the core's English labels unless an
existing UI translation matches.

The developer-only probe retains its no-initialization default. For cores that
require content, explicitly use original/legal test content:

```sh
python3 tools/make-nes-options-fixture.py /tmp/original-options-test.nes
retrorun-core-options-probe /system/cores/fceumm_libretro.so /tmp/fceumm.xml \
  --test-content /tmp/original-options-test.nes
```

This opt-in mode copies at most 16 MiB of test content into a private temporary
directory, directs system/save/assets requests and relative writes there, and
initializes/loads/unloads/deinitializes the trusted core without running frames.
The directory is removed after normal completion/errors; a killed process may
leave disposable temporary files for the caller to clean. It is not a security
sandbox for untrusted libraries. The three-second process deadline remains.
Neither the launcher nor the profile service executes this probe during normal
operation; the resulting XML is shipped as backend data.

RetroRun's optional Flycast game-performance catalog is applied later inside the
runtime. If enabled separately, it may replace some tuning values from the
launch configuration; the default RetroRun OS image leaves it disabled. Explicit
manual-override precedence over that optional catalog remains separate runtime
integration work.

The AmberELEC comparison used local `dev` revision `36ab7f96`, particularly
`packages/ui/emulationstation/config/es_features.cfg` and
`packages/games/tools/retrorun/retrorun.sh`. Its ROM/system/global lookup order is
preserved; its shell rewriting of the shared runtime file is not reused.

## Core compatibility and source

The existing `<retrorun><core>` is always compatible. Optional alternatives are
declared in the systems configuration, independently of the renderer:

```xml
<retrorun>
  <core>snes9x2010_libretro.so</core>
  <systemCores>/system/cores</systemCores>
  <userCores>/storage/cores</userCores>
  <cores>
    <core label="Snes9x 2005">snes9x2005_libretro.so</core>
  </cores>
</retrorun>
```

Only installed regular files declared compatible are offered. Merely placing
another system's core in the directory does not make it selectable. **Stable**
explicitly selects the read-only system copy; **User override** selects the
writable copy and does not claim it is the latest release. Removing a selected
core fails with an actionable error; it does not silently substitute another.
The configured default preserves the existing user-first/system-fallback rule.
Core selection and individual setting overrides do not erase one another.
Save directories and ROM identity continue through the existing launch pipeline.

## Build and distribution

```sh
cmake -S components/core-manager -B build-core-service -DBUILD_TESTING=ON
cmake --build build-core-service
ctest --test-dir build-core-service --output-on-failure
cmake --install build-core-service --prefix /tmp/core-service --component core-manager
```

The combined build enables the service by default; it can be disabled using
`RETRORUN_BUILD_CORE_MANAGER=OFF`. A legacy image without the helper retains
default launching if there are no core preferences; saved preferences require
the helper, so they cannot be silently ignored. The new menu reports an absent
helper. The already-built alpha10 factory image remains unchanged. Inclusion in
the next complete OS image requires a corresponding independent package and
updated source archive/pins after this candidate is accepted.


Installed catalog discovery also supports existing writable system configurations
without `<coreOptions>`. The backend first uses a `core-options` directory beside
its executable (portable candidates), otherwise `../share/retrorun-core-manager/
core-options` relative to its executable directory (installed prefix). An explicit
`<coreOptions>` remains authoritative. Discovery occurs only per service request,
never per UI frame, and does not rewrite user configuration or profiles.


## Optional in-game managed persistence

RetroRun OS opts in with `<managedSettings>true</managedSettings>` inside a
system's `<retrorun>` launch configuration. The core manager then always supplies
a private derived configuration, including when no overrides exist. It adds
`retrorun_profile_mode = managed` and the helper, systems, preferences, system,
ROM and active-core context. This requires the matching managed-profile runtime.

In RetroRun's Settings menu, **Save changes to** selects **Game** (the initial
choice), **System**, **Core**, or **General**. Select the destination before
changing an option. Changes are saved individually through the core manager's
locked, validated, atomic preferences writer. The effective order is game >
system > core > general > base configuration > runtime/core default. Core scope
uses the active libretro filename; game scope retains the complete normalized ROM
path and system ID. Account credentials retain their existing global storage;
they are never sent through helper command-line arguments or scoped profiles.

Without the explicit mode parameter, RetroRun retains its original menu and
active-config persistence, including on AmberELEC and ArkOS. Managed helper
failure never falls back to rewriting the base configuration. Selecting a broader
scope does not remove existing, more-specific overrides.
