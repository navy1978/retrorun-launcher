# Console shell: inspection and incremental plan

Systems remains the default startup section. There is no additional Home screen.
English is the default UI language. This plan records requirements 26–44;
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
opens existing Settings or About menus. Their confirmation and cleanup behavior
is preserved. Overlays own navigation while open; shoulder input is ignored
there. START opens a compact menu: Scrape current system, Restart (Launcher/System),
Quit. Every execution requires confirmation with Cancel selected by default.
Tools -> Settings retains the complete menu (including refresh/animations).
SELECT opens a read-only Quick Info panel with four icon rows: time, date, IP,
battery/charging. Full device/version details remain under Tools -> About -> Info;
START and SELECT replace each other and B closes the current overlay. Both dim
the existing view without reconstructing it. Tools -> About retains info/credits.
Normal views no longer display or sample battery, IP or clock. Quick Info samples
those structured backend values on opening and at most every five seconds while
visible. Icons/textures remain cached across openings; About caches static
device/version details. There is no More Info button in Quick Info. Unknown values
are marked unavailable. Quick Settings controls and richer metrics are future work.

B/ESC at the Systems root does nothing. From Games it returns to Systems; from
another section it returns to the saved Systems/Games browsing location. Window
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
   language selection are not implemented yet. No custom XML translation format.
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

## Pending: favorite toggle and star

Provide a controller-first action to add/remove the selected game as a favorite,
reachable in about one or two actions. Decide its shortcut against existing
controls (Y is reserved for global search); do not duplicate input handling.
Show a small star beside every favorite game's name in game lists and the
Favorites section. Use a cached theme icon, with space reserved so long titles
and their scrolling do not overlap it. Reuse Game::favorite and the shared lazy
library cache; Favorites launches through the same existing game pipeline.

Persist the change across launcher exits, game sessions and reboots. Inspect
current gamelist writing before selecting the persistence path; preserve all
unrelated metadata and XML fields, stage updates and replace atomically where
supported. Update the in-memory item and Favorites immediately without rescanning
the ROM collection. This is planned work, not implemented by this note.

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

## Pending: volume feedback

When launcher volume is raised/lowered, show a small transient on-screen icon
and level indicator, similar in purpose to EmulationStation's feedback. Reuse
the existing `retrorun-device` hardware-key/ALSA control path through a small
portable feedback backend; read the effective level from that backend where available rather than inventing a percentage.
Cache icon/text resources and redraw only on a changed level or overlay expiry.
Repeated presses update the same overlay and extend its brief visibility.
Keep system/game selection and menus intact; RetroRun owns feedback during a
running game. No permanent polling, extra audio service or per-frame subprocess.
This is a requested follow-up, not implemented by the library-cache increment.

## Pending: switch systems from a game list

Left/Right while browsing Games should open the previous/next nonempty system's
game list, as in EmulationStation, through the existing navigation/input path
and shared library. Keep Systems' existing Left/Right carousel behavior and
L1/R1 top-level section switching. Preserve per-system selection where practical,
reuse cached lists and respect overlay input ownership. This is a requested
follow-up; it is not implemented by the persistent-cache increment.
