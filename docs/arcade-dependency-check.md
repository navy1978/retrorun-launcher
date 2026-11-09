# Arcade pre-launch dependency validation

The launcher checks the **resolved core and content request**, after per-game
core selection, BIOS-source projection and saved-state selection. It does not
infer a core from a folder name. FBNeo and MAME 2003-Plus are supported, including
Arcade/MAME/Neo Geo, `arcade-tate`, `fbneo-tate` and user-defined `-vertical`
collections using either core. Other cores retain the existing firmware policy.

An on-demand `retrorun-arcade-check` worker uses existing ServiceJob IPC. The SDL
thread displays a cancellable checking panel and polls nonblockingly. It retains
the exact resolved launch request. Cancellation terminates the job; no late result
can launch a different game. Missing BIOS, missing parent data, missing CHDs and
invalid/incompatible contents use the existing confirmation dialog with Cancel
selected by default and an explicit **Launch Anyway** action. An unavailable,
failed or timed-out validator logs/notifies and continues normal launching.
No emulator option, renderer, input, save file or ROM content is changed.

## Official DAT pairing and installation

DATs are metadata, never ROM/BIOS downloads. OS assembly indexes the official DAT
from the **same pinned source revision** as each packaged core:

- [FBNeo official DAT directory](https://github.com/libretro/FBNeo/tree/master/dats)
- [MAME 2003-Plus official metadata](https://github.com/libretro/mame2003-plus-libretro/blob/master/metadata/mame2003-plus.xml)

`tools/compile-arcade-dat.py` is a build-host tool only. It parses the XML DAT once,
records source URL/revision and DAT SHA-256, and writes `index.xml` plus indexed
`records.bin`. The bundle is bound to SHA-256 of the **final installed, stripped
core bytes**, in `retrorun-system` post-install (after core package stripping).
Python, raw DAT parsing, network access and core loading are not used at runtime.
Runtime reads the small index and only the selected game's dependency records.

Bundles live at `/usr/share/retrorun-arcade-check/<core filename>/`. A custom core
may provide a deliberately paired sibling `<core path>.arcade/` bundle using the
same build tool and a verified official source revision. A changed/unrecognized
core, missing bundle, invalid record digest, unsupported format or unknown game
produces **validation unavailable**, never a guessed missing BIOS. Arbitrarily
rebinding an unrelated DAT to a core is not a compatibility audit.

## Set formats and core rules

Required game records are checked by actual uncompressed size and streamed CRC32,
including renamed entries and data within merged archives. ROM lists from clone
parents are not blindly appended: a clone must not require every different parent
program ROM. DAT inheritance locates candidate parent archives and identifies
which required bytes are shared. Full non-merged games with their BIOS/parent data
included do not require separate BIOS or parent ZIPs.

`CoreRules.h` owns core-specific archive formats, BIOS search locations and
unsupported option handling; the index/CRC/cache engine is separate.

- MAME searches the actual content directory for parent/BIOS ZIPs.
- FBNeo also searches the selected system/BIOS directory's `fbneo/` subdirectory
  and root for DAT-related archives, matching its `locate_archive` implementation.
  ZIP and 7z are supported. No sibling normal/TATE folder is implicitly searched.
- BIOS alternatives explicitly grouped in MAME DATs are alternatives, not a list
  of BIOS files all required simultaneously.
- FBNeo DATs can include alternative BIOS revisions without marking their
  optionality. If BIOS data is partly present but necessity cannot be established,
  verification is inconclusive. It never demands every BIOS revision.
- Forced MAME BIOS choices and FBNeo's CRC-bypassing patched-set option are
  explicitly inconclusive. Their settings are not changed.
- Missing required CHD filenames can be reported. Existing CHD contents cannot be
  certified from a byte hash (DAT CHD hashes describe logical data), so those sets
  remain inconclusive. Samples are not falsely treated as mandatory BIOS data.

Rules/provenance: [FBNeo](https://docs.libretro.com/library/fbneo/) and
[MAME 2003-Plus](https://docs.libretro.com/library/mame2003_plus/).
A CRC mismatch establishes incompatible or damaged contents, not a unique ROM-set
release: the checker does not claim to identify an exact alternate version.

## Cache, resource limits and diagnostics

Caches use the launcher's existing writable cache parent, under `arcade-check/`.
Safe SHA-256 filenames distinguish actual core/ROM/BIOS paths. File fingerprints
include device/inode, size, nanosecond mtime and ctime. Core/record hashes are
reused only for unchanged fingerprints. Results include every candidate dependency
path, even absent files, so adding a BIOS or replacing a parent invalidates a
negative result. Relevant configuration and index changes invalidate checks too.
Files changing during a check make it inconclusive; cache writes are atomic.
Unwritable/full caches never prevent validation or launching. Result entries are
bounded to 256 with maintenance outside rendering. There is no library scan at
startup. Hash records are small and per core/bundle resource.

Decoding streams through a 64 KiB buffer. Limits: 65,536 archive entries, 2 GiB
total decoded bytes, 20 seconds of validation work, 32 dependency records,
1 MiB per record, 8 MiB index, 192 MiB worker address-space cap and 25 seconds CPU.
The supervisor additionally bounds wall time to 30 seconds. Reaching a work limit
is unavailable, not evidence of bad ROMs. Rendering, input and game throughput
remain under the existing launcher/emulator paths.

Logs include actual core, ROM and BIOS paths, matched source revision, status,
cache hit, decoded byte count and elapsed milliseconds. These are checker timing
measurements, not emulator FPS or physical RG351MP performance claims.

## Tests and remaining validation

Synthetic local tests cover split/merged/full non-merged sets, CRC-renamed members,
missing/invalid BIOS and parent archives, cache invalidation, changed cores/DATs,
corrupt ZIPs, 7z, ambiguous BIOS alternatives, CHDs, unreadable caches and unknown
sets. Real SDL tests cover per-game override resolution, Cancel, Launch Anyway,
valid/inconclusive continuation and cancellation while the worker is running.
Tests never contact servers or contain game/BIOS assets.

Physical RG351MP checks remain: large cold/warm ROM sets, actual full non-merged
and split sets from both core versions, SD1/read-only SD2 BIOS sources, cancellation
on slow storage and exit/relaunch. No frame-rate improvement is claimed.
