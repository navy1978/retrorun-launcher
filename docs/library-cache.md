# Lazy game-library cache

`Application` owns one portable `GameLibrary`. Opening a system asks the library
for an immutable shared game vector. The first request uses the existing
`RomScanner` and metadata parser; subsequent unchanged requests reuse the same
vector without rescanning ROMs, parsing XML, sorting or copying game strings.
`GameListView` retains snapshot ownership, so eviction/refresh cannot leave a
view holding dangling game references. Reopening its current snapshot also
preserves selection, text and artwork textures. Switching to another system
keeps the existing artwork cleanup policy; textures are not added to the library.

There is no eager startup metadata load, background worker or per-frame cache
check. Startup's existing nonempty-system probes remain. On system entry, only
the ROM directory and gamelist file timestamps/existence/size are checked.
Directory changes or metadata edits invalidate that entry. System name,
resolved ROM directory and extension list identify snapshots; relative and `~/`
paths use the scanner's existing resolver. Explicit Refresh systems and completed
scraping invalidate both caches before rebuilding the visible list. Normal
startup retains valid disk entries.

The default LRU retains at most four snapshots within an estimated 8 MiB game
metadata budget. Accounting includes vector capacity and string capacities; it
is a conservative estimate, not a hard process RSS bound. Cache keys/container
bookkeeping and renderer resources are separate. An oversized list can still be
shown, but is not retained by the cache after its view releases it. A view's
currently owned snapshot remains alive even when evicted. No assets are preloaded.

`LibraryCache` adds **persistent snapshots** in
`$XDG_CACHE_HOME/retrorun-launcher/library`, falling back to
`$HOME/.cache/retrorun-launcher/library` (absolute paths only). On RetroRun OS,
HOME is `/storage`, so this stays on the writable Linux partition. It is separate
from ROMs, saves and the scraper provider cache. An absent/unwritable cache
falls back to the normal scanner; it never prevents browsing or launching.

The GUI still exits during a game, releasing its metadata/textures as before.
The replacement process can reconstruct the selected system from a valid disk
snapshot instead of rescanning, parsing XML and sorting. Startup still parses
the small systems configuration and probes for nonempty systems. SDL startup,
artwork loading and display handoff remain separate costs. A log records data
source (`scan`, `disk cache`, `memory cache`) and list retrieval time on entry;
that time is not first-frame or complete game-return latency.

The binary format has an explicit version, fixed little-endian numbers, full
identity/revision verification and an integrity checksum. It preserves every
Game field. Cache files are limited to 8 MiB, strings to 1 MiB and entries to
100,000 games; decoding validates lengths/counts/trailing bytes before accepting
it. These limits only disable caching, not the scanner's ability to show a list.
The checksum detects accidental corruption; local cache files are not a signed
metadata source. Writer uses an exclusive temporary file, fsync and atomic
rename, preserving the previous file if staging fails. Interrupted temporary
files are ignored. Unsupported/corrupt snapshots are rebuilt on demand.

Disk retention is bounded to 32 MiB/64 completed files, pruned by write time on
successful cache writes, not on every frame/read. It is best-effort if the cache
directory cannot be modified. RAM eviction remains LRU within the existing
estimated 8 MiB/four-system budget. A large list may use disk caching even when
it is too large to retain in the RAM cache. Normal gameplay causes no cache
rewrite when the source stamps are unchanged. Explicit Refresh removes owned
completed cache files; unrelated files are preserved. If removal fails, disk
reads are bypassed for this process and a diagnostic is logged.

Stable collection-wide references, Favorites/search indexing and favorite
writing remain separate follow-ups. This is not an eager collection-wide index.

Timestamp checks are inexpensive freshness hints, not full content hashing.
On coarse timestamp filesystems (including exFAT), same-size edits with preserved
or indistinguishable timestamps may require explicit Refresh systems. No ROM
hashing, recursive scans or filesystem watcher is introduced to handle this.
External metadata edits do not repaint a currently open list until it is
reopened/refreshed; scraper completion explicitly refreshes it.

Build and tests:

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

Tests cover snapshot reuse, preserved metadata, additions/deletions, metadata
updates/deletion, changed configuration roots/extensions, explicit invalidation,
LRU ordering, oversized entries and ownership after eviction. SDL view tests
also check shared ownership and selection preservation with renderer recreation
and idempotent cleanup. On RG351MP, compare first and repeated system entries,
then verify refresh/scrape updates and normal game launch/return. Functional
unit tests are not a hardware responsiveness benchmark.

For a large synthetic fixture (no playable ROM contents):

```sh
python3 tools/prepare-library-fixture.py /tmp/synthetic-10000.tar.gz --count 10000
mkdir /tmp/retrorun-library-test
tar -xzf /tmp/synthetic-10000.tar.gz -C /tmp/retrorun-library-test
cmake --build build --target library-benchmark -j4
./build/library-benchmark scan /tmp/retrorun-library-test/roms /tmp/retrorun-library-test/cache
./build/library-benchmark library /tmp/retrorun-library-test/roms /tmp/retrorun-library-test/cache
./build/library-benchmark library /tmp/retrorun-library-test/roms /tmp/retrorun-library-test/cache
```

Each invocation is a new process; the library mode also measures a repeated
request in that process. Oversized metadata may intentionally exceed the RAM
retention budget, so trust the reported source rather than assuming a RAM hit.
Measurements use OS page caches normally; they are not cold power-on results.
The benchmark executable is excluded from normal builds and OS installation.
Its optional `process_peak_rss_mib` value comes from `getrusage`: it is the
process lifetime high-water mark, not simultaneous current memory or total GPU
usage. Later rows in the same invocation retain the earlier peak. Compare fresh
processes for memory measurements, and keep the dataset/path/compiler identical.

First scans transfer parsed metadata strings into the final game vector instead
of retaining a duplicate copy. Case-insensitive sorting compares characters
directly without allocating lowercase copies per comparison. Existing cache
formats, metadata content, file discovery and ordering semantics are preserved.
