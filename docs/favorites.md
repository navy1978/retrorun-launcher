# Favorites

In a system game list, press **X** on the controller (**F** on the keyboard) to
open Game Options, then choose Add to favorites or Remove from favorites. A cached Tabler star PNG appears beside its name, independently of font glyphs.
Its fixed gutter remains separate from scrolling titles. `Y` remains
reserved for global search. L1/R1 select the top-level **Favorites** tab; Up/Down
select a game, A launches it, X opens its context menu, and B preserves the current tab. Each collection row includes the system name.

`FavoriteStore` reads launcher-owned `favorites.xml` beside `es_systems.cfg` once
at startup. Its overrides are keyed by system ID and the scanner's normalized
absolute ROM path. Without an override, the original gamelist `<favorite>` value
is used. An explicit false override can remove an imported favorite. New choices
are saved with a temporary file, fsync and atomic replacement before changing
in-memory state. Failed saves leave the previous choice intact. Invalid existing
favorites data disables writes for that session rather than overwriting it.
The store is bounded to 1 MiB / 4096 explicit overrides. ROM moves require marking
the game again; automatic path migration and gamelist export are future work.

The original `gamelist.xml` and its other metadata are never rewritten. The
immutable GameLibrary snapshots and persistent cache remain valid. In normal system lists, star changes
invalidate game text only and preserve selection and loaded artwork. Removing
a collection row rebuilds that collection view and its artwork cache on demand.

`collectFavorites` uses the existing GameLibrary one system at a time and retains
only favorite metadata plus its source system ID. Fonts and collection data load
on first explicit entry, not during startup. The collection is reused until a
favorite changes or an explicit refresh/scrape invalidates it. Opening Favorites
for the first time can load previously unopened systems from disk cache or scan
uncached systems; large-library incremental indexing/benchmarks remain future
work. There is no independent scanner, per-frame filesystem work or background
thread.

`Application::selectFavorite` resolves the original configured System and calls
the same `launchGame` / GameLauncher / session supervisor pipeline as normal
browsing. ROM identity, core choice, BIOS/save paths and argument construction
remain owned by that pipeline. The session carries a validated `favorites` or
`systems` origin. A game launched from Favorites returns to that tab with the
same system/ROM selected; normal system-list launches return as before. Launcher
restart from Favorites also preserves this context. The GUI still exits fully
during gameplay. Favorites metadata is rebuilt lazily from the existing shared
RAM/disk library cache on return; no separate ROM scanner is introduced.

The checkpoint format is `RRLS2` with a section field; old `RRLS1` checkpoints
remain readable and default to Systems. The supervisor accepts an optional
`--resume-section favorites` prefix and forwards it to the resumed GUI without
changing any emulator argument. Deploy the matching GUI and supervisor together.
If the chosen favorite was removed or its system is unavailable, the Favorites
tab shows the remaining collection (or its normal empty state).

## Verification

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

Tests cover imported favorites, true/false overrides across restart, same ROM
paths in different systems, XML escaping, aggregation and removal, original
metadata preservation, shared snapshot reuse, failed atomic replacement and
cached PNG star rendering without losing selection. Test ROMs are temporary text
fixtures, not playable assets.

On the console, mark Tetris with X -> Add to favorites, switch to Favorites and check its system
label/artwork/metadata. Launch with A, quit RetroRun normally and verify the Favorites tab, selected game
and star. Restart the launcher, check persistence, then remove with X -> Remove from favorites and verify
it disappears from Favorites and loses its star in the normal list. Also try
removing the last favorite and B/START/SELECT while in the collection. Verify
accented labels and hints in both supported languages. Large-library first-open
latency, memory after collection use and all physical controller cases still
need hardware validation.
