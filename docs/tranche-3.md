# Tranche 3 — combined test candidate

Alpha14 was built, verified, flashed and booted on RG351MP. The maintainer
accepted File Manager and clock refinements, including the subsequent Apply
routing/SDL timer fixes. Those fixes currently run through reversible service
overlays; the original alpha14 image file predates them. The consolidated source
and OS package export include them for the next complete image.

Implemented:
- Full-screen native File Manager: regular-file copy/move/delete, file batches,
  rename, folder/empty-text creation, folder totals, bounded text and PNG/JPEG/BMP
  viewers. Image fit/original/pan/previous-next; folder deletion includes nested
  content after explicit irreversible-action confirmation. File/folder icons use
  SDL primitives. Copy/move still operate on regular files only.
  OS helper owns mutations; fixed64KiB buffers, no ROM-sized copy buffer.
  RG351MP exFAT exclusive rename fallback was tested on the actual SD. Cooperating
  writers serialize; external SFTP edits are not an isolated transaction.
- Settings: automatic network time through the existing ConnMan Clock API (the active
  NTP owner on RG351MP), with systemd-timesyncd stopped for manual mode; manual
  local clock with a field-based arrow picker, validation, persistent last-known
  time and safe restore. Left/right selects a field, up/down adjusts it, A confirms
  before applying; B cancels. Invalid month/day combinations clamp safely.
  Existing IANA timezone and date/clock formats are reused. Without a working RTC,
  offline time cannot be inferred while the device is powered off.
- Global RetroRun controls and independent hotkey; matching system/game overrides
  retain game > system > global precedence. Launcher navigation is unchanged.
- Explicit HTTPS/SHA256 core updates, native ELF/libretro validation, version/
  provenance, previous-core rollback and stable fallback. References to removed
  user cores are migrated without clearing other settings, favorites or activity.
  Updates require an explicit core-updates.xml manifest: no public feed or automatic
  download is invented. Updated binaries may require a refreshed option catalog.
- 21 configured systems /15 exact core catalogs. Six new ARM64 cores: YabaSanshiro,
  ParaLLEl N64, PPSSPP, Virtual Jaguar, DOSBox Pure and Beetle VB. Naomi/Atomiswave
  reuse Flycast. Actual MP ABI/options audits passed; actual game performance is
  still a hardware acceptance task. PSP assets use read-only OS paths and writable
  saves. Jaguar cartridges use HLE or user-supplied BIOS, without embedded dumps.
- Cartridge ZIP streaming/extraction tested for eleven extensions, including a
  64MiB fixture with bounded RAM. Native Naomi/Atomiswave/DOS archives stay intact.
  No disc-set ZIP or PSP ZIP support is advertised. Frontend extraction has a
  512MiB member limit; emulator/core memory use remains a separate concern.
- Saturn boot serial and PSP ISO/CSOv1/CHD/PBP identification; all21 synthetic
  scraper pipelines pass. Exact archive hashes can miss repackaged native ROM sets;
  missing metadata is preferable to guessing a match.
- Flycast catalog recommendations preserve explicit options and chosen cores.
  Catalog remains off by default.
- One-time profile migration adds new systems and extends recognized old default
  extensions while preserving custom profiles, metadata, favorites and statistics.

Verification: final Linux76/76 including the full application clock-picker
regression; OS73/73 after the SDL timer fix, ARM SDK builds, actual
MP core metadata/ABI probes and disposable exFAT file operations. Synthetic tests
are not actual gameplay validation. No cold-boot, autonomy or FPS target claimed.

## One combined maintainer pass

1. First boot: correct device/version, all appropriate game folders, SSH/SFTP and
   preserved data. Empty systems stay hidden. Try one game and return.
2. Tools -> File Manager: copy/move/delete disposable files, batches with Y and
   X Options, rename/create, text paging and image fit/original/previous-next.
   Check B restores the folder/selection. Never use valuable files for deletion QA.
3. Settings -> Date & Time: timezone, automatic time OFF, valid manual local time,
   then automatic time ON again. Check date/clock presentation and reboot persistence.
4. Settings -> Controllers & hotkeys: configure a game button, test in RetroRun,
   restore Auto; test system and game overrides. Keep a usable hotkey to exit games.
5. Core Manager: check stable/user versions. Updates require a curated manifest;
   verify previous/stable restore and unrelated settings preservation where available.
6. New systems: supply owned games/required BIOS, test launch/return and actual
   gameplay separately for Saturn/N64/PSP/Naomi/Atomiswave/Jaguar/DOS/Virtual Boy.
7. Test supported cartridge ZIPs; do not expect multi-file disc archives to extract.
8. Scrape a representative new-system game; distinguish actual matches/unmatched
   results. Check optional Flycast profile keeps manual options.
9. Regression: favorites/statistics, save slots, UI audio/volume, display sleep,
   Quick Info/START menus, clean reboot/shutdown and settings persistence.

Not included: text editing, recursive directory copy/move, rclone/remote
backup, public core-download feed, full suspend/power-key policy changes and
tranche4 features. 351Files builds for comparison but is not shipped by default;
no measured resource superiority of the native manager is claimed.

Post-flash fixes: explicit utility request routing and power-action whitelist;
ConnMan Clock API controls the actual NTP owner; SDL uses monotonic clock ticks
so manual/NTP wall-clock changes cannot trigger the screensaver immediately.
Real Soulcalibur CDI and Daytona CUE identification/artwork checks pass.
