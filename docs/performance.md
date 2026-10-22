# Launcher rendering and measurement

CPU percentages here use **100% = one CPU core**, not the entire RK3326.
The first working target is at most 20% of one core while browsing the default
UI, with lower usage on static screens. This is a benchmark target, not a
promise for all themes, devices or library sizes.

## Rendering policy

- Cache logo-list labels and images in six bounded visible-row slots, with
  separate count labels. Systems, Activity collections and Tools use static
  top-aligned rows even when general animations are enabled. Changing a label replaces
  its slot. Clear textures before their
  renderer is destroyed and before closing fonts or SDL_ttf.
- Wait for SDL events when the screen is static, with a 100 ms housekeeping
  timeout. Input wakes the wait; the timeout does not add 100 ms to input latency.
- Redraw static screens on input, window events, renderer replacement or visible
  status/progress changes. Sample battery/network/clock only while SELECT Quick Info is visible, at most
  every five seconds; redraw only when displayed values change. Closed overlays
  perform no Quick Info status polling. Separately, battery warnings read only
  capacity/power state every 30 seconds while awake (first sample after five seconds);
  no interface enumeration or work while asleep. Threshold checkpoints use /run.
- Continue rendering during overflowing game text or enabled system effects.
  Pause system effects under menus and outside the systems view. Cap
  rendering near 60 FPS even if the backend does not provide working vsync.
- While the display is asleep, yield for up to 50 ms between SDL queue checks.
  The shipped SDL2 KMSDRM backend otherwise falls back to pumping input every
  millisecond inside SDL_WaitEventTimeout. Awake input/rendering is unchanged;
  no second input backend is introduced. Wake input is still consumed by the
  existing release guard.
- No additional background thread or resident performance service is needed.

Future XML themes should resolve layout/assets when loading and cache textures.
Animations should explicitly request frames; an unchanged theme should let the
application wait for input. XML parsing must stay out of the frame loop.

## Reproduce CPU/RSS measurements

From the development host, with the console reachable by SSH:

```sh
python3 tools/benchmark-launcher.py root@CONSOLE_IP \
  --identity /path/to/ssh-key --known-hosts /path/to/known_hosts \
  --label systems-idle --interval 10 --samples 3 --context --memory
```

Leave the selected screen unchanged during sampling. Repeat on the game list
with overflowing text, with short text, and during navigation. Compare the same
hardware, governor, display mode and content. Keep startup, scraping and game
execution separate from idle samples. Record whether the UI is responsive and
visually correct; CPU/RSS measurements do not measure frame rate or input latency.

The script reads process CPU ticks, uptime and resident pages from Linux procfs,
and tick/page sizes from the process auxiliary vector. All timing and reporting
run on the development host; nothing is installed as a benchmark daemon.
A process/console restart or a different executable at a sampling boundary
invalidates the comparison. A complete game launch/return between two boundaries
cannot be detected: do not interact with the console during an idle measurement.
Check the script exit status before accepting a report; earlier output may be
incomplete if a later sample fails.

## Measure completed game returns

The existing supervisor reports `Game exited with status N` or `Game terminated
by signal N`. The resumed GUI reports `Launcher ready` after its first complete
present/handoff attempt. Read those existing markers without installing a tool
or changing the launcher/runtime:

```sh
python3 tools/benchmark-launcher.py root@CONSOLE_IP \
  --identity /path/to/ssh-key --known-hosts /path/to/known_hosts --game-returns
```

Start and exit a real game normally before collecting the report. Repeat several
times with the same content/settings. The command reads at most the latest 2,000
current-boot service journal records; `--journal-lines` accepts 1–10,000. It does
not launch games, press buttons, restart services or include ROM paths/raw log
messages in its output. A boot/process mismatch, failed launch/resume, incomplete
pair or reversed timestamps cannot become a successful sample. Crashes and
nonzero exits remain separate from the normal-exit min/median/max summary.

`journal_exit_to_ready_ms` uses journal reception timestamps, not exact runtime
event timestamps. Normal-exit stdout is flushed by the supervisor just before
GUI exec; signal messages use stderr. This is a software proxy for reconstruction
of the restored view, including initialization, cache retrieval and first present.
It does not measure the delay from pressing Exit to emulator termination, nor
physical pixel visibility. An empty report means no completed measurement,
not zero latency. A journal tail can omit earlier exits; repeat with a larger
bounded tail if necessary. This is independent of CPU/RSS sampling.

For an effects comparison, use Tools → Settings → Theme → Animations: OFF, close the menu and
measure the same game list/transition scenario. Repeat with ON. Systems and
Activity collection rows are now static and do not animate under either setting.
The saved setting in `launcher.xml` also allows testing persistence after a
launcher restart. Sample after initialization; menu rendering and library scans
must not be included in an idle comparison. CPU/RSS alone do not establish FPS
or battery impact.

## RG351MP initial comparison, 2026-10-18

RetroRun OS alpha1, KMSDRM 640x480, ondemand governor, one visible Game Boy system.
Three approximately five-second intervals per case, one launcher process:

| Case | CPU, one core | Process RSS |
| --- | --- | --- |
| Previous launcher, systems screen idle | 58.01–59.29% | 41.65 MiB |
| Cached labels and event-driven rendering, systems idle | 3.00–3.28% | 36.52 MiB |
| Updated launcher, game list with scrolling metadata/description | 11.21–11.57% | 39.41 MiB |

The updated build also includes the status bar and ROM visibility filtering.
These short samples establish a first result for this UI, not a full theme,
boot-time, energy, PSS or sustained frame-rate benchmark. Recheck with larger
libraries, artwork sets and future animated themes. Game launch/return needs
interactive regression checks on the console.

## Context and measurement limits

`--context` collects product/build identity, device model, kernel, governor,
frequency limits, systemd timing/critical chain and the first `Display ready`
journal entry, plus the first `Launcher ready` event when available. This happens once before the timed CPU samples. Missing optional
information is marked unavailable; no network credentials or user config is read.
`--memory` reads summed procfs smaps values once after the CPU intervals: RSS,
PSS, private clean/dirty mappings and swap, where permitted. PSS apportions shared
pages; neither RSS nor PSS fully accounts for GPU/display-driver allocations.
No target Python, installed monitoring agent or permanent sampling process is
required. This is a Linux target tool run from macOS/Linux development hosts.

Systemd's kernel/userspace duration excludes firmware and U-Boot. `Display ready`
is logged before fonts, visibility probing and the first rendered frame: it is
an early renderer proxy, not proof of a usable launcher. `Launcher ready` is
emitted once per GUI process after presenting the complete default/restored view
and attempting the boot-framebuffer handoff. It records section/view, visible
system count and initialization-to-present duration from a steady clock. Resume
loading is included; process exec/linker work before initialization is excluded.
It adds no recurring clock sampling, file reads or per-frame log output.
SDL presentation can queue work before pixels are physically visible, so this
remains a software proxy. Measure power-button to usable UI separately with an
external recording. A boot with an older GUI may have no ready marker; absence
must remain unavailable rather than zero. The first marker can belong to a
later live-update process, so it must not be treated as a cold-boot result.

For a comparable baseline, record screen, theme, effects preference, content,
SD card, power state, governor and image build. Use the same scenario and timing
on AmberELEC; its idle CPU/RAM/boot values cannot be inferred from our measurements.
Repeat cold power-on checks separately from warm restarts and launcher-only
restarts. Game launch/return, cached list opening, FPS and input latency require
separate measurements; the idle sampler does not establish those metrics.

## RG351MP alpha5 baseline, 2026-10-19

Packaged launcher `a7f0715`, OS alpha5 (source published as `c5ef430e`),
KMSDRM 640x480, default theme, static Systems screen, 5 visible of 13 configured
systems. Default effects are off and no launcher.xml override was present.
Governor ondemand, CPU limits 816–1368 MHz. Three remote intervals of about
5.4–5.6 seconds, no UI input or game launch during sampling:

| Measurement | Observed |
| --- | --- |
| Launcher CPU, one core | 2.93–3.14% |
| Proc stat RSS | 38.27 MiB |
| One later smaps RSS / PSS | 35.60 / 33.96 MiB |
| Private clean / dirty mappings | 25.68 / 8.04 MiB |
| Process swap | 0 MiB |
| Systemd kernel + userspace | 2.502 + 4.693 = 7.195 s |
| First Display ready journal proxy | 7.232 s after kernel monotonic origin |

Proc stat RSS counters and a later smaps snapshot need not match: counters can
be approximate and the observations are not simultaneous. GPU memory is outside
this accounting. This short baseline is not a frame-rate/latency result or a
cold power-on measurement, and cannot establish a percentage gain over
AmberELEC without matching baseline tests.

The critical chain identifies systemd-hwdb-update before udev as a concrete boot
candidate: it recompiles an 11.7 MiB database in volatile `/run/hwdb.bin` each
boot, taking 2.879 s in this run. The inherited patch relocates the database to
/run; the image has no precompiled vendor database. Keep hardware properties and
hotplug behavior intact. Investigate generating the vendor database during the
build and retaining correct handling of user hwdb overrides before changing the
boot service. No hwdb service was disabled by this benchmark work.

## RG351MP persistent-cache stress test, 2026-10-19

Synthetic dataset: 10,000 zero-byte `.gb` files on the actual exFAT GAMES
partition, with about 6 MB of explicitly synthetic XML metadata (including
realistic-length descriptions). Cache files reside on writable Linux storage.
Actual RG351MP, alpha6, ondemand 816–1368 MHz, release SDK build. Diagnostic
executable is temporary and is not installed into the base OS.

| Data-loading path | Observed time |
| --- | --- |
| Existing scanner (XML + discovery + sorting) | 1294.43 ms |
| First library load, including persistent write | 1543.82 ms |
| Disk cache, first request in three new processes | 85.98–86.76 ms |
| All measured disk reads, including repeated requests | 79.04–99.97 ms |

OS filesystem caches remain enabled; no kernel cache-drop or cold-boot test was
performed. The first scanner pass can include colder filesystem effects, so this
is an observed workload comparison, not a controlled claim about the entire
return cycle. The measured code constructs the shared game vector and does not
include SDL startup, first rendering, RetroRun exit or display handoff.

This dataset exceeds the default estimated 8 MiB RAM retention budget; repeated
requests intentionally use disk snapshots rather than retain the large list in
the library cache. The active view still owns its displayed vector.

A separate actual UI test contains the 10,000 synthetic entries plus one real
Tetris entry, with isolated config/state/save/cache paths. Its first uncached
list load was 2220.68 ms. One subsequent memory snapshot after that cold load:
proc status RSS 59.78 MiB / peak61.25 MiB; smaps RSS57.74/PSS56.12 MiB.
GPU buffers are excluded. This stress case exceeds the indicative 50 MB launcher
RAM target and needs further measurement/optimization. Normal small-library
baselines cannot be extrapolated from it. No claim about UI frame rate or full
game-return latency follows from the list-loading numbers.

The maintainer then launched the real Tetris entry and exited normally. The
replacement GUI restored the same selection and loaded 10,001 games from disk
in **92.54 ms**, without a new scan. Process status RSS was 47.18 MiB / peak 48.61 MiB;
smaps RSS 44.69 / PSS 43.07 MiB. These are new-process snapshots, excluding GPU buffers;
they do not remove the above first-scan memory concern.

Journal observations: game-exited log 2548.896202 s, new launcher 2548.902431 s,
Display ready 2549.120984 s, list-loaded 2549.261715 s, selection-restored 2549.469681 s
(kernel monotonic origin). Game-exited to selection-restored log interval was
about 573 ms, including a render call before the latter message. This is a software
proxy from process completion, not a measured interval from the user's Quit
press or a physical display recording. The first uncached UI entry was a
different startup scenario; do not treat it as a matched full-return baseline.

## Volume feedback candidate spot check, 2026-10-19

The notification receiver uses the existing event-loop housekeeping interval,
with one bounded nonblocking socket queue check per iteration. No extra timer,
thread, daemon or repeated mixer/filesystem reads are added. Rendering occurs
on notification and timeout (or when the underlying screen already animates).

A short MP candidate observation returned 2.98–3.20% of one core, proc stat RSS
42.62 MiB; later smaps RSS38.04/PSS36.35 MiB and no swap. GPU buffers are excluded.
This was not a controlled matched screen/input comparison, so it establishes
no percentage overhead, frame-rate or energy result. Physical key/hold tests
and interaction latency are separate validation.

## RG351MP display-sleep candidate, 2026-10-20

RetroRun OS alpha7, KMSDRM 640×480, ondemand 816–1368 MHz, same boot and
launcher preferences, six visible systems. Backlight `bl_power=4` before and
after each measurement; no game running. The accepted Tools build was compared
with a fresh process containing only the standby event-wait change.

| Display asleep | CPU, one core | Timed samples |
| --- | --- | --- |
| Existing SDL_WaitEventTimeout fallback | 3.48–3.95% | 2 × about 6.3 s |
| SDL queue checks with 50 ms yielding | 0.62–1.26% | 3 × about 6.4 s |

The new loop retains the existing SDL queue and wake-input release guard.
Linux 33/33 tests, SDK build and the actual-device event-wait test pass.
The maintainer subsequently accepted physical wake/input/game-return behavior. Short CPU
samples do not establish battery savings or measured wake latency. The 50 ms
interval bounds the added application wait, not the complete hardware/display
wake path. Different cached data after process restart prevents attributing
memory differences to this change; GPU/driver memory is outside the sampler.

## RG351MP first-scan follow-up, 2026-10-20

Accepted source dd001e7 compared with metadata transfer and allocation-free title
comparison, using the same release SDK, actual alpha7 RG351MP, ondemand
816–1368 MHz and the same hidden, isolated exFAT fixture: 10,000 empty `.gb`
files with synthetic metadata. The running GUI remained asleep throughout;
no user ROMs, preferences or catalog paths were changed. Filesystem caches stayed
enabled and both executables ran on the same dataset/path.

| Path | Accepted scanner | Optimized scanner |
| --- | --- | --- |
| Three independent scanner runs | 1228–1250 ms | 1024–1043 ms |
| Two additional alternating old/new runs | 1231–1232 ms | 1034–1042 ms |
| Scanner process peak RSS | about 33.0 MiB | about 33.0 MiB |
| First library load including snapshot write (one run) | 1463 ms | 1291 ms |
| Disk snapshot reads | 84–98 ms | 83–96 ms |

The persistent-cache files have identical SHA-256 checksums, covering ordering,
metadata and serialized identities. Unit tests also check case/prefix ordering,
long descriptions, all media/metadata fields and filename fallbacks.
These short observations show less first-scan work, with no measured reduction
in process peak RSS. This high-water mark includes XML parsing and discovery;
the measurement does not isolate the phase responsible for the peak.
Cache reading is unchanged within observed variation.
The diagnostic process excludes SDL/UI memory; these values establish neither
full launcher RAM nor end-to-end launch/return latency, FPS or battery savings.

Separate GUI observations, with no user input and three roughly 6.3-second
intervals per case: accepted logo-list build asleep (`bl_power=4`) used
0.16–0.32% of one core, proc stat RSS 41.46 MiB; the subsequent optimized build
awake on static Systems (`bl_power=0`) used 2.99–3.02%, proc stat RSS 41.25 MiB.
Later smaps RSS/PSS were 35.90/34.28 MiB asleep and 35.85/34.22 MiB awake.
Different processes and display states make these observations separate
baselines, not an optimization comparison or evidence of reduced energy use.
The optimized warm GUI initialization-to-present marker was 388.388 ms, with
six visible systems. This was a live launcher restart, not a cold OS boot.

## Tools, search and Activity service budget

New network/search helpers run only for explicit requests; neither remains
resident during ordinary browsing. ConnMan scanning remains explicitly requested.
Search results are capped at100; the disk index is capped at50,000 games/16 MiB.
Index preparation may take longer on a very large library and stays asynchronous.
Controller diagnostics poll the existing input object at10 Hz only while visible.
Explicit audio tests queue a half-second signal and close the audio device.
The gameplay supervisor adds no polling during gameplay; one bounded completion
helper runs after exit to record elapsed session time. Its cost must be included
in future return benchmarks rather than assumed free.

Initial installed candidate RSS on an empty Systems view was38,412 KiB
(37.51 MiB), KMSDRM640x480, with no new helper process resident. This is one
post-start snapshot, not a full memory/performance matrix or gameplay-return result.
