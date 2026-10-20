# Console shell: inspection and incremental plan

Systems remains the default startup section. There is no additional Home screen.
English is the default UI language; Italian is selectable under Tools -> Settings -> Language
using [PO/MO catalogs](localization.md). This plan records requirements 26–44;
phase A and the bounded RAM/persistent library-cache increments are implemented.
The remaining phases below are future work.

## Existing components and limits

- `Application` owns the SDL event loop, `View::Systems/Games`, renderer and
  menus. Keyboard/controller handlers are the existing input mechanism. There
  was no top-level section model before this change.
- `SystemListView` is the current system carousel despite its class name. Keep
  its floating/sliding animation, optional static mode and two-entry icon cache.
- `GameListView` shares an immutable current-system game snapshot and owns selection, cached text/artwork
  and scrolling. Switching sections must not call `setContent`, `refreshSystems`,
  XML parsing, or texture cleanup on these views.
- `Game` already contains `favorite` and `playCount`, but no last-play timestamp.
  Those fields are parsed from gamelist XML; play history is not yet recorded.
- `GameLibrary` lazily shares per-system `RomScanner` snapshots with the game
  view. It retains up to four recent systems within an estimated 8 MiB metadata
  budget. `refreshSystems` still probes for nonempty systems. This is not yet a
  collection-wide search/favorites index; extend the shared library rather than
  introducing independent scans for those views. See [library cache](library-cache.md).
- `GameLauncher::prepare/launch`, `LauncherSession` and the small C supervisor
  are reusable for every game entry point. The GUI still exits during gameplay;
  no shell/UI process is retained alongside RetroRun. Existing selection resume
  is not evidence that the selected game was actually played.
- `OptionsMenu` already supplies confirmed power/restart actions, scraper,
  refresh and animation toggle. `InfoMenu` already supplies About/info/credits.
- `readSystemInformation` and `readDeviceStatus` already isolate OS reads in
  `platform/`; do not introduce competing Linux parsing inside new SDL views.
  System information currently returns presentation strings, so Quick Info needs
  a structured snapshot. StatusBar already caches text/icons and samples slowly.

## Phase A: implemented

`app/Navigation` owns just Systems/Favorites/Activity/Tools. `ui/ShellView` draws
cached section labels and a compact Tools list. `Application` routes L1/R1 (or
Page Up/Page Down) through its existing handlers. Left/right remain carousel
controls. The section indicator is at the top; the selected tab has a solid red highlight.
The duplicate Systems heading is removed and the game header reserves the tab row.

The underlying Systems/Games location, selected game, scroll timing and artwork
cache remain alive when changing sections. Tools remembers its selected row and
opens Settings or About. Language is under Settings. Their confirmation and cleanup behavior
is preserved. Overlays own navigation while open; shoulder input is ignored
there. START opens a compact menu: Scrape current system, Restart (Launcher/System),
Quit. Every execution requires confirmation with Cancel selected by default.
Tools -> Settings contains Theme, Language and Screensaver; power actions remain under START.
SELECT opens a read-only Quick Info panel with four icon rows: time, date, IP,
battery/charging. Full device/version details remain under Tools -> About -> Info;
START and SELECT replace each other and B closes the current overlay. Both dim
the existing view without reconstructing it. Tools -> About retains info/credits.
Normal views no longer display or sample battery, IP or clock. Quick Info samples
those structured backend values on opening and at most every five seconds while
visible. Icons/textures remain cached across openings; About caches static
device/version details. There is no More Info button in Quick Info. Unknown values
are marked unavailable. Quick Settings controls and richer metrics are future work.

B/ESC does nothing at the root of every top-level section (Systems, Favorites,
Activity and Tools). From a system game list it returns to that system selection;
inside an overlay it closes or goes back within that overlay. Window
close and explicit confirmed system/restart actions remain available. Favorites
and Activity are honest unavailable screens in this phase, not fabricated data.

Files: `Application.{h,cpp}`, `Navigation.{h,cpp}`, `ShellView.{h,cpp}`,
`SystemListView.cpp`, `CMakeLists.txt`, `tests/NavigationTests.cpp`.

## Backend inspection

Inspected the local AmberELEC source at `36ab7f96` and the current RetroRun OS
package overrides; this is source evidence, not a new hardware validation.

| Concern | Existing implementation | Direction |
| --- | --- | --- |
| Wi-Fi | ConnMan 1.42, D-Bus, `wpa_supplicant`; `connmanctl` client, `iw` | Reuse ConnMan for state, scan, connect/authentication; scan on request only |
| Network persistence | `/storage/.cache/connman`, optional main config under `.config`; runtime state `/run/connman` | Let ConnMan own remembered networks; do not duplicate secrets |
| Time synchronization | `systemd-timesyncd`, setup script/drop-ins; ConnMan NTP disabled by recipe | Keep one sync owner; no boot-time wait for online/NTP |
| Timezone | IANA `tz` package, `/usr/share/zoneinfo`, `tz-data.service`, `/storage/.cache/timezone`, `/var/run/localtime` | Validate an IANA identifier and use existing backend persistence; account for absent RTC |
| Localization | gettext build package, optional glibc locales; inspected ES gettext/libintl wrapper | Prefer standard PO/MO catalogs; evaluate libintl/glibc footprint and explicit launcher language selection |

Source locations: `packages/network/connman/{package.mk,system.d,scripts}`,
`packages/virtual/network/package.mk`, `packages/sysutils/systemd/{package.mk,scripts}`,
`packages/sysutils/tz/{package.mk,system.d/tz-data.service}`,
`packages/devel/{glibc,gettext}/package.mk`. RetroRun OS disables background Wi-Fi
scanning and removes the inherited NTP setup/wait units; verify actual enabled
services and available tzdata before wiring controls. Do not re-enable the old
EmulationStation/Python administrative stack to obtain settings screens.

RetroRun already owns rcheevos (`src/services/achievements.cpp`, `rc_client`) and
supports tokens as well as legacy password login. Reuse token/session handling;
never create another achievements runtime or add password persistence. Raw
core serialization exists in `src/core/savestate.cpp`; naming, slots, screenshot
association, restore command behavior and core-version compatibility still need
an integration contract before a save-state browser/resume feature is built.

## Next phases and proposed files/interfaces

1. **Quick Info and common overlay behavior (initial subset implemented).** Evolve `platform/SystemInfo.*`
   into `SystemInfoSnapshot` plus `SystemInfoService` (or equivalent small API),
   reusing `DeviceStatus`. Add `ui/QuickInfoOverlay.*`; coordinate a single active
   overlay in `Application`. SELECT toggles Quick Info, START toggles Quick
   Settings, B closes; opening either replaces the other without rebuilding the
   underlying screen. Keep About/details/credits reachable through Tools.
   Collect static data lazily and cache it. Read dynamic data on opening and at
   a low frequency only while visible. Use proc/sys, `statvfs`, `getifaddrs` or
   native macOS APIs through the backend, not shell subprocesses or UI parsing.
   Hide unknown fields; fit the useful subset on one screen. Free memory means
   available memory, not total RAM. **Move IP and the other duplicated status
   data off the normal Systems/Games screens into SELECT Quick Info**, per the
   maintainer's latest direction; do this with the replacement overlay, so the
   information stays accessible, including battery/network/clock information.
2. **Localization baseline, Favorites/basic Activity.** Investigate/build/test
   GNU gettext PO/MO catalogs on macOS and the minimal Linux image before adding
   more settings labels. Add `i18n/Messages.*`, `locales/*.po`, CMake catalog
   preparation and a launcher-language preference independent of Linux locale.
   New shell message IDs currently stay in one table, in English; catalogs and
   language selection are now implemented in the candidate; see
   [localization](localization.md). No custom XML translation format.
   Build on `library/GameLibrary.*`'s lazy per-system snapshots with stable
   `(system ID, ROM path)` references. Persistent snapshots already support
   process replacement; aggregate favorites through the shared library.
   Record bounded local history only for actual game launches; introduce
   `ActivityStore` and `Game::lastPlayed` only with persistence semantics defined.
   All entries call the existing game launch pipeline; extend session resume
   state deliberately when non-Systems launch origins become available.
3. **Search and Quick Settings.** Add an indexed `SearchView` on Y, showing game
   and system, without per-query filesystem scans. Add `QuickSettingsOverlay`
   using the same visual/ownership rules as Quick Info. Expose only verified
   controls: volume, brightness, Wi-Fi, optional Bluetooth/performance/decoration,
   plus Full Settings. No unsupported dummy switches. Keep existing power actions
   reachable during migration.
4. **Tools/service contracts.** Extend Tools gradually: Network, Controllers &
   Hotkeys, Scraper, Cores, Backup & Restore, Appearance, Language, Date & Time,
   RetroAchievements, System and About. Introduce small `WifiService`,
   `TimeService`, `DeviceControls` interfaces only when a UI uses them. macOS
   native/mock backends allow testing without a console; Linux details stay out
   of SDL rendering. Destructive/system actions retain confirmation.
5. **Linux wiring.** Connect ConnMan/D-Bus and existing timezone/time services.
   Test scan/connect/disconnect/persistence, offline time and reboot behavior on
   RG351MP. Do not add boot network dependencies, persistent scans, or a second
   network/time daemon. Avoid a heavy desktop settings/security stack.
6. **Deeper Activity/RetroRun integration.** Group Continue, Recent, States,
   Achievements and Screenshots within Activity. Account settings belong in
   Tools. Inspect runtime state formats/APIs before launch/resume work. Load
   screenshot thumbnails lazily with a bounded texture cache.
7. **Generic Backup & Restore.** Explicitly selected user-supplied URLs only;
   directory/file selection can cover BIOS, saves, states, configs and artwork,
   not just ROMs. No configured-URL auto-downloads, game search/catalog URLs or
   proprietary BIOS sources. Stage and validate downloads, then replace
   atomically where supported, preserving good existing files after interruption.
   Separate optional legal Test Content from backup restoration; BIOS import/
   expected names/hash checks remain distinct. This is not a package manager.

Phases A–3 and mock service contracts can be tested on macOS. Actual display,
controller, power, wireless, timezone persistence and performance require Linux
hardware checks. Runtime achievements/resume require RetroRun; network/time/
power/storage controls require OS backends. Common actions should take about
one or two inputs; rare administration stays deeper under Tools.

## Image packaging decision

Keep one image per device, as confirmed by the maintainer. Share code, packages
and compatible build artifacts internally. Do not pursue a universal boot image
or complicate boot-time detection. Simplify user download selection using clear
device/version labels and first-start identity checks instead. The roughly80MiB
download size is compressed and is not the partition footprint.

## Favorites: candidate implemented

X in a game list (F on keyboard) opens the favorite action menu; confirming it toggles a cached star, with atomic launcher-owned
`favorites.xml` overrides preserving imported gamelist metadata. Favorites is a
lazy collection over the shared GameLibrary and uses the existing launch pipeline.
See [favorites](favorites.md) for tests, limits and session-return behavior.
Manual handheld acceptance and large-library collection benchmarks remain pending.

## Pending: inactivity and display sleep

Appearance should offer a Screensaver / Display sleep timeout with four choices:
Off, 1 minute, 3 minutes (initial default), 5 minutes. Persist the preference in
launcher settings, independently of the animation preference. The default is a
starting design choice to validate on hardware; the user can disable it.

After launcher inactivity, stop animations, scrolling, rendering and closed-menu
status polling; blank the image and switch off the backlight/display through a
small portable display-control backend where supported. A black frame alone must
not be presented as backlight/panel power-off. Use native/mock behavior on macOS.
No animated screensaver, periodic file scan, additional daemon or polling thread.
The existing event loop should wait for input/deadlines while asleep.

Wake on controller/key input, restore the previous brightness and browsing state,
and consume the wake event so it does not also launch a game or select a menu
action. Define held-button and repeat handling to avoid a second accidental
activation. Idle timeout and display sleep belong only to the launcher; RetroRun
owns input/display while a game runs. A game session, power operation or firmware
update must not be interrupted by this timer. System shutdown remains separate.

First evaluate retaining the launcher asleep in RAM with its metadata, selection
and artwork cache intact. Compare CPU wakeups, actual power, RAM and wake latency
on RG351MP before choosing to exit it. Only if measured benefit warrants it,
consider a deeper idle mode using existing device/supervision infrastructure and
saved selection; define intentional-exit/restart behavior so systemd Restart=always
does not immediately relaunch it. Do not add an independent permanent watchdog.
Display/backlight support and safe wake behavior require actual hardware tests.

## Transient volume feedback

A small read-only speaker icon, red bar and percentage appear for 1.8 seconds
when hardware volume changes. Repeat extends the same overlay, including at
0/100%; the theme provides normal/muted Tabler PNGs. It draws above the current
screen or menu without consuming input or rebuilding navigation. Text/icons
are cached and released before renderer/TTF destruction.

RetroRun OS `retrorun-device` still owns input and ALSA adjustment. After a
successful change it reads the effective raw mixer value and publishes a
normalized hardware-range percentage via a nonblocking local Unix datagram.
It does not publish for the Fn brightness shortcut or change the volume policy.
The launcher backend owns `/run/retrorun-launcher/volume.sock`; the existing
systemd RuntimeDirectory supplies its parent. Protocol is exactly
`RRV1 <0..100> <CLOCK_MONOTONIC milliseconds>`. No durable files or mixer reads
are introduced in the GUI. Missing receiver during gameplay is expected; sender
never waits/retries. The GUI closes/unlinks its socket before process replacement.
Unsupported platforms use a stub with no fabricated volume level.

The existing event/housekeeping loop performs a bounded nonblocking queue drain,
coalescing at most 64 messages to the latest valid value. When idle this uses the
existing 100 ms wait (up to 100 ms notification latency); there is no extra timer,
background thread or service. This is an IPC queue check, not a filesystem/mixer
poll. Malformed/out-of-range, future and older-than-1.5-second messages are discarded.
Overlay expiry requests one repaint; it does not request continuous animation.
The reported percentage is linear in the hardware control range, not perceived
loudness/dB. RetroRun remains responsible for its own in-game display.

A matched launcher and device service are required for the notification. The
launcher remains usable without this optional backend on older images. Physical
key/hold/menu/game-return checks and idle CPU comparison belong to the device
validation, beyond the portable UI and Linux IPC tests.

## Switching systems from a game list

Left/Right while browsing Games opens the previous/next visible system's game
list, wrapping at the ends. Visibility still comes from the existing nonempty
system filter; no additional ROM scan is introduced for navigation. Keyboard
arrows and controller D-pad share the existing keyboard action routing for
this shortcut. L1/R1 continue switching top-level sections and Systems retains
its existing carousel. Open overlays consume input before browsing actions.

Lists use the shared RAM/disk cache and the existing launch pipeline. A small
in-memory map remembers each visited system's selected ROM path; if the ROM was
removed, selection falls back to the first item on refresh. With one visible
system, Left/Right is a no-op. Current game selection after a process restart
still uses the existing session file; other systems' per-visit bookmarks are
not persisted across GUI process replacement. No per-frame map/filesystem work.

## File manager evaluation

Proposal only: evaluate one on-demand file manager under Tools -> Files, starting
with [351Files](https://github.com/Tardigrade-nx/351Files). The inspected AmberELEC
recipe pins a7bb75dafca5c3f8e50e0f456b7ec249a69e1346 and uses SDL2, SDL2_image,
SDL2_ttf, SDL2_gfx, freetype and ALSA. The alternative inherited recipe is
rs97-commander-sdl2 (DinguxCommander), with a similar dependency set and two panes.
Do not ship both by default. Measure incremental size, RAM, startup and actual
controller/return behavior before selecting a package. Reuse the session
supervisor so the launcher can release memory while the tool runs; deliberately
extend resume origins to return to Tools while preserving the browsing selection.
Start in
writable games/user storage, retain read-only system protection, and explicitly
refresh/invalidate relevant library data after file operations. Desktop exFAT
and SFTP access remain separate from this on-console UI. No package or menu
entry is implemented by this proposal.

## BIOS preflight warnings

Before a game launch, check required BIOS/firmware for the selected core/system
and effective system directory, then warn when missing. Inspect RetroRun and
the actual shipped cores/configuration before declaring a file mandatory;
distinguish optional firmware, HLE alternatives and region/config-dependent
requirements. Show expected filenames and search directory, with validation
hashes where verified. Keep launch checks in a portable preflight/backend, not
in SDL rendering, and reuse the existing launch/confirmation pipeline. Do not
scan BIOS every frame, invent requirements or download proprietary BIOS.
Decide warning/continue behavior from actual core capabilities. The shipped-profile candidate is implemented; see [catalog and firmware checks](system-catalog.md)
for required/optional policies, region/checksum limits and test coverage.

## Pending: complete tested-family coverage

The current RetroRun OS profile provisions 13 systems/9 distinct cores. Compared
with RetroRun's documented historically tested families, the profile lacks
N64, PSP, Naomi, Atomiswave, Atari Jaguar, DOS, Virtual Boy and Saturn. Track
system configuration, provisioned folders, an architecture/backend-compatible
core, ROM extensions, firmware and actual RG351MP validation together. Multiple
PlayStation or SNES cores are alternatives for the same system, not a reason
for duplicate system folders. Naomi/Atomiswave need their own configuration even
when sharing a Flycast binary. Historical runtime compatibility is not evidence
that every current core build will work on this particular image/device.

## Planned: choosing among alternative cores

Support a per-system default and an optional per-game override, resolved as
game choice -> system choice -> OS recommended default through GameLauncher.
Suggested UI: Tools -> Cores -> System for defaults; game context -> Core with
Use system default plus available compatible alternatives. These are proposed
locations; no new shortcut is assigned over Y/search or existing controls.

Treat core identity and build channel as separate preferences. For example,
Genesis Plus GX is the core; Stable/Latest selects its tested system copy or
user override. Explicit Stable must bypass the current override-first resolver.
Preserve legacy resolution when no new preference is configured. A small
build/profile catalog should map IDs to filenames, supported systems/target
ABI, recommendation and verified firmware requirements. UI stores IDs rather
than distributing executable paths. Check availability on menu/preflight, not
every frame, and do not dlopen cores into the GUI to discover them.

Persist launcher-owned preferences atomically in writable configuration. Missing
selected cores should produce an explicit fallback choice; do not silently
change core while resuming a state. Save states are not assumed portable across
cores/versions. Core selection can be built first without implementing downloads
or a full update manager: system defaults, then per-game overrides, then build
channel/update UI. Current single-core configuration remains unchanged.

## Pending: archive-aware launching

NES currently accepts extracted `.nes` files only. The pinned RetroRun loader
passes a path/raw bytes without ZIP extraction; the inspected FCEUmm recipe
source (b5e3566515c27dc66c9c20572171673126532e06) declares fds/nes/unf/unif and
block_extract=false. Do not enable ZIP visibility alone. Add bounded on-demand
archive preprocessing with deterministic member selection, CRC/size checks,
no directory traversal and explicit behavior for ambiguous multi-ROM archives.
Keep archive identity for metadata/selection and define stable save filenames,
staging lifetime and supervisor cleanup/recovery across game exit/crash. No
startup extraction or per-frame archive inspection. Scraper must hash the actual
ROM payload rather than ZIP container bytes. Current workaround is a one-time
extraction of the user's own ROM; this is not automatic ZIP launch support.

## Requested: Tools and Settings organization

Next menu iteration: move the implemented Language picker under Tools -> Settings.
Settings must contain appearance/theme (including existing animation controls),
language, date/time and brightness settings as their backends become available.
Remove restart and shutdown from Settings; confirmed power/restart actions remain
in START. SELECT remains read-only Quick Info.

Tools should contain Settings, File Explorer, Internet Connection and on-demand
utilities to test the joypad, audio and rumble. Keep About and other useful tools
organized here rather than duplicating administrative actions inside Settings.
Diagnostics must not require permanent background processes. Inspect SDL input,
audio/haptic capabilities and the actual device before implementing the tests;
show rumble/brightness controls only where supported. Networking, date/time and
brightness must keep portable service/backend boundaries.

Theme, Language and Screensaver are now implemented under Settings.
File/network/diagnostic utilities and date/time controls remain pending.

## Pending: transient action notifications

Add a small in-launcher toast (Growl-style) for completed actions, such as
"Added to favorites" / "Removed from favorites", and clear failure feedback.
Use localized labels, a short automatic timeout and a bounded queue/coalescing
policy. Show success only after the action has succeeded (for favorites, after
atomic persistence). Preserve browsing/overlay state and controller focus.
Reuse the SDL event loop and cached text/icon rendering; no external notification
service, per-frame allocations, file polling or new background threads. Stop
redrawing after expiry. Keep placement consistent with the existing volume OSD
and quick overlays, so messages do not hide essential controls. This feature is
planned, not implemented by the rounded-tab styling change.

## Current UI polish candidate

Selected top tabs have rounded upper corners and square lower corners, drawn
with a fixed batch of SDL rectangles. No new image textures or UI dependency.
The systems image fits two thirds of the previous maximum dimensions. The
selected system's recognized ROM total (`Games: N`, localized) appears above
its image; the system position (`1 / 5`) appears below. Both labels are cached,
and position changes only with system navigation. The ROM count loads lazily
for a selected system with no XML/artwork parsing, is reused during browsing,
and is refreshed by entering its game list or explicitly refreshing systems.
External ROM changes require one of those refresh points; there is no watcher.
Count failures display `?` rather than inventing a successful zero total.

Favorites does not repeat its section title below the selected top tab. Normal
game lists retain their system name as catalog context. Quick Info and Quick
Menu share font size, title/row/footer geometry and neutral row background.
Quick Info retains its four icons and structured values, with no selectable row;
A and Up/Down leave it read-only. Existing slow sampling, cached textures and
idempotent font/renderer cleanup remain in place.


## Shared controls and Tools typography

All top tabs have a white outline with rounded upper corners. Inactive tabs
remain transparent; the selected tab has a red fill. Tools rows use the same
font face and 20-point size as game-list names, opened lazily on first use.

A shared 36-pixel footer separates controller help from content with a dark
background and divider. A/B/X use circular badges, START/SELECT and shoulder
buttons use capsules, and directional controls use SDL-drawn arrows. Hints
follow the current screen or overlay; Quick Info shows only close/back.
Localized captions and geometry are cached until context, language, font or
width changes. No new input handler, service or rendering dependency is added.


## Connected active tab

The shared page-top border follows the existing tab baseline and is interrupted
under the selected tab. The active tab retains its red fill, rounded upper
corners and white top/side outline, with no bottom edge. Inactive tabs remain
closed, outlined tabs. All bounds come from the existing width-based tab layout;
labels, dimensions, L1/R1 switching and underlying views are unchanged. Root
Favorites/Activity/Tools no longer advertise B as a way back to Systems.


## Context menus (X / keyboard F)

X on a selected system opens System Options with Scrape current system. X on a
game, including a Favorites row, opens Game Options with Add to favorites or
Remove from favorites according to FavoriteStore's cached state. A confirms the
existing operation; B dismisses without changing data. No second input or launch
pipeline, new library scan or new service is introduced. START/SELECT retain
their roles. Scrape opens a Cancel / Only missing games / Overwrite found games
choice before starting network work; B returns to its originating context menu.

Future candidates inspired by [AmberELEC's EmulationStation menus](https://amberelec.org/guides/menus):
scrape one game, edit metadata, per-game core/aspect/scaling settings, view save
states and game media. Implement only when the corresponding backend exists;
these are proposals, not additional installed entries. Existing planned core
selection, Activity and media work should be reused.


## Missing game artwork

GameListView still lazy-loads SDL_image textures and caches failed loads. Its
FramedImage component now draws missing artwork as a native state in the same
caller-supplied artwork area, fitted to the system reference aspect ratio:
black fill, the same thin subdued frame as valid covers, an SDL-drawn
missing-image symbol with red slash, and localized NO IMAGE / AVAILABLE text.
No placeholder asset, new font or additional dependency is used. Two lazy text
cache entries survive game changes; relative geometry updates only on bounds,
font or language changes. Narrow/short bounds simplify to one line or icon only.

Successful textures retain the previous centered, aspect-preserving fit and
frame. Empty paths, missing/corrupt files and texture query/copy failures use
the fallback. Metadata starts below the reserved artwork bounds for every state,
so landscape/portrait/missing covers do not shift the surrounding text. The same
component handles normal game lists and Favorites, with/without descriptions.
Cached failures are retried on normal artwork-cache reset/refresh, not per frame.

UI checks cover portrait/landscape/square/tiny bounds, absent/corrupt paths, cached
success/failure, explicit recovery, game/favorite switching, fixed metadata
positions and resized software outputs. Physical appearance remains a separate
handheld check. System icons keep their separate existing rendering.


### Correction: match the system cover shape

The missing-cover rectangle must not fill an arbitrarily tall reserved column
when real covers are square. The component now shares its aspect-fit calculation
between valid images and placeholders. GameListView remembers the first usable
cover dimensions for each source system in the current view. If the first
selected game has no artwork, a lazy lookup tries up to eight other metadata
image paths for that system, retaining the first successful texture in the
existing cache. It does not scan directories or revisit those reference paths
per frame. With no usable reference, the view uses a neutral square until a valid
cover becomes available.

Favorites supplies original system IDs through a small resolver, so GB and NES
reference shapes remain independent inside one collection. Explicit artwork-cache
reset clears reference dimensions; metadata stays anchored below reserved space.
Successful artwork retains its own aspect ratio. A mixed artwork catalog can
contain different formats: missing artwork follows its first usable system
reference, since no intrinsic dimensions exist for a missing file. Future theme
layout rules can provide an explicit format where needed.


### Matching cover frames

Valid and missing cover states now call the same one-pixel frame function, with
the same gray tone and two-pixel spacing around the fitted picture. The missing
cover no longer has a brighter white outline drawn on a different edge. Its
icon/text remain white and red-accented. This preserves the successful cover
rendering and makes transitions visually consistent.


## Theme settings and action feedback implemented (2026-10-19)

See [theme settings](theme-settings.md): metadata visibility with centered list,
None/Slide/Fade systems transitions, bounded action toasts and configurable
display sleep now supersede the corresponding pending items above.
No ES theme adapter, network service or diagnostic utility is introduced.

## Low-battery notifications

Show a localized launcher notification when discharging battery charge reaches
or crosses 20%, 10% and 5%. Reuse the existing action-toast presentation and
portable battery backend. Track thresholds to avoid repeating a notification
at every sample; suppress discharge warnings while charging and handle absent
or invalid battery readings. If the first valid reading is already below a
threshold, show only the most urgent applicable warning rather than stacking
three notifications. Do not add a daemon, per-frame sysfs reads or continuous
monitoring to the UI. Choose a sensible low-frequency sample and rearm policy
during implementation, independent of Quick Info being open.

Implemented by BatteryMonitor; see the sampling, persistence and rearm policy below.

### Notification vibration

Every launcher notification must also trigger a short vibration, including
favorite/settings/scraper feedback and the 20%/10%/5% battery warnings. Centralize
this in the notification path using a small portable haptic backend, after
verifying actual device support. Keep vibration nonblocking, bounded and
coalesced for rapid notifications; unsupported devices retain visual feedback.
The SDL backend now implements this for action toasts and volume notifications,
with a 90 ms pulse, 150 ms coalescing and a safe no-op on unsupported hardware.
Tools → Settings → Notification vibration enables/disables it, independently
of UI effects and animations. Disabling also stops an active pulse.
Battery warning events use this same path. No polling thread or daemon.

## Horizontal confirmation buttons

Confirmation dialogs show a clear question and two horizontally arranged
buttons below it: OK on the left and Cancel on the right. The selected button is
red; both have white outlines and inactive buttons are black. Left selects OK,
right selects Cancel, A activates the selection and B cancels. Movement does not
wrap. Up/down does not change the selected button. Cancel is selected on every
entry. Existing restart/shutdown requests and return-to-parent behavior remain
unchanged; the underlying screen is retained. Scraping keeps its separate
Cancel / Only missing games / Overwrite found games selection.

Geometry derives from the shared QuickOverlayLayout. Labels/textures are cached
and localized, and the footer uses horizontal navigation hints. Tests cover all
three power/restart actions, cancellation/default reset, repeated input, and
side-by-side rendering/focus at 320×240, 640×480 and 1280×720.


## Notification placement and motion (2026-10-20)

Volume uses a bottom-left lane above ControlHints; action toasts use the matching
bottom-right lane. Shared geometry keeps both panels aligned and separate,
including 320-pixel-wide outputs. Both have a one-pixel red outline, dark fill
and cached white text/icons. A common monotonic timer provides 180 ms cubic
entry/exit slides toward their respective screen edges, with a static hold.
Repeated events coalesce and extend the hold without replaying the entrance.
Animations OFF shows/hides immediately. The existing event/render loop animates
only the moving phases; no additional target textures, workers or services.

Battery threshold alerts and notification vibration are described below.


## Credits entrance and section headings

Credits start below the clipped content viewport and enter from its lower edge,
including when the sequence loops. The full viewport remains available for
reading. Normal/fast speeds and A toggle/B close remain unchanged. A `# ` prefix
in resources/credits.txt explicitly marks section headings rendered in red; the
prefix is hidden. Body text stays white. Textures and layout are still prepared
once per viewport width, not per frame. Attribution text is unchanged.

## Row alignment

Menu and game names align left, with a fixed favorite-star gutter for every
game. Setting names align left and current values align right in separate bounded
columns. Titles and confirmation buttons remain centered. No navigation changes.

Before idle display sleep, playing music and UI cues fade to silence over 300 ms.
Input during the fade cancels sleep. Audio devices are released when sleep begins
and Credits music restarts on wake through the existing page lifecycle.

## Battery warnings

While awake, the launcher samples the battery five seconds after initialization
and then every 30 seconds. The backend reads capacity and power state directly;
no Wi-Fi enumeration, subprocess, network call or background thread is involved.
Unknown/invalid battery information and charging/external power produce no alert.

Discharging at or below 20%, 10% and 5% generates the existing action notification
and respects Settings → Notification vibration. If a sample crosses multiple
thresholds, only the most urgent new warning is displayed. A threshold is not
repeated until charging recovers at least three percentage points above it.

A tiny atomically replaced /run/retrorun-launcher/battery-alerts checkpoint
preserves warnings across launcher restart and game return. It is volatile across
OS reboots and does not write to the SD card. Unsupported platforms remain silent.
While the GUI is absent during gameplay, RetroRun continues owning runtime feedback;
this monitor does not add a daemon or run inside RetroRun. Physical battery tests
remain necessary; backend tests use isolated fixtures without changing real sysfs.

## Tools logs and date/time candidate

Tools includes Logs alongside Settings and About. Its read-only viewer opens at
the newest visible lines, scrolls with Up/Down, loads older/newer pages with
Left/Right and refreshes on A. B returns to Logs, then Tools. START/SELECT replace
the viewer with their usual overlay without rebuilding the underlying screen.
The current-boot system journal is read through the OS's existing libsystemd,
loaded only while requested; no journalctl subprocess, polling or new daemon.
File pages read at most 32 KiB; journal pages read at most 128 bounded records.
Only visible wrapped lines own text textures. Rotation/truncation reopen safely.

The pinned RetroRun runtime `56fddbafa2e579860a893b6027f35d98d8893700` reads
`retrorun_log_level` (`ERROR`/`DEBUG`) and `retrorun_log_to_file` from its explicit
configuration. File logging writes `retrorun.log` beside that configuration,
replacing it on each launch. Changes apply to the next game. The last-game view
therefore shows the most recent recorded session; enable file logging and launch
a game to create one. Early launch failures are available in the system journal.
The launcher patches only the selected key atomically and preserves other
settings/comments. Multiple distinct runtime configurations disable the global
setting until explicit profile selection is supported. macOS retains the file
viewer/settings with an unavailable system-journal backend.

Settings → Date & Time controls the launcher date order (YMD/DMY/MDY) and 12/24
hour presentation. The IANA area/city picker is exposed where the RetroRun OS
backend is supported. It lazily reads zone1970.tab, validates TZif files under
zoneinfo and reuses `/storage/.cache/timezone` plus `/var/run/localtime`, matching
the existing tz-data.service. Rules/DST belong to tzdata and libc. Runtime link
failure restores the previous persisted setting. The development host's global
timezone is not changed. Automatic synchronization/manual clock setting remain
a separate backend integration step.

## Activity: initial recent-game collection

Activity now opens a recent-game collection using the existing game-list view.
The first entry is the latest launched game; A uses the normal launch path,
X uses the shared context menu and L1/R1 changes sections. B remains a no-op at
this top level. Launch/quit restores the Activity tab and selected game.

`activity.xml`, beside launcher configuration, stores up to 32 unique system/ROM
references, last-launch epoch timestamps and launcher-observed launch counts.
This is separate from scraped metadata, favorites and gamelist play statistics.
It starts empty; past sessions are not invented or inferred from filenames.
A staged bounded XML update is committed by the libc session supervisor only
when the runtime executable starts successfully. An executing runtime that
subsequently fails initialization can still appear: this records launches,
not measured play duration or successful core emulation.

On entering Activity, only referenced systems are resolved through GameLibrary's
existing RAM/disk cache. Missing systems/ROMs are skipped. Metadata reflects the
current library; no parallel metadata index or eager artwork load is introduced.
XML/history work never occurs in the rendering loop or while a game runs.

Continue Playing with state restoration, browsable save states, achievements and
screenshots remain later Activity phases. RetroRun already contains state-loading
and achievement runtime code; integration must use its verified implementation
and core/configuration identity. A recent-game launch does not force a save state.

## Logo-list / screenshot prototype

Systems uses up/down to select static vertical Art Book Water logo rows.
Activity opens a matching two-entry collection selector: Last played and
Screenshots. A enters, B returns to collections; L1/R1 still changes top-level
section. Existing recent-game launch/context/return behavior is preserved.
Left/right still changes system from a normal game list.

The gallery resolves explicit retrorun_screenshot_folder settings relative to
runtime working directories. It scans on first opening or X refresh, never at
normal startup/per frame. PNG is RetroRun's verified capture format. The catalog
retains at most 512 entries and examines at most 16,384 directory entries; a
partial/unavailable catalog is indicated. Explicit root symlinks are supported,
file symlinks/non-regular/hidden/nested files and files above 16 MiB are omitted.
Only the selected PNG is decoded: dimensions are checked before SDL_image,
at most 4096 per axis / 4 Mi pixels, and the texture is downscaled to the output.
A enlarges; B collapses/returns; selection and caches survive quick overlays.
Refresh is explicit. No files are modified or deleted by gallery navigation.
Filename and filesystem modification time are shown; a shared capture folder
cannot reliably identify the game/system, so no association is invented.

The compact visual trial halves both logo dimensions and row height relative to
the first vertical-list trial. Visible logo textures remain bounded to six slots.
Asset source/PNG hashes and CC BY-NC-SA notices are kept in the built-in theme;
original SVGs/importer are development sources, not an installed SVG engine.
