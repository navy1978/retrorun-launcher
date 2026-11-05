# Vintage missing covers

Missing artwork is composed on CPU during scraping. The immutable library keeps
original/custom artwork in `Game::image`; synthetic paths are never stored there
or beside ROMs. The menu consumes a completed surface/PNG. A stable selection
looks up RAM/disk immediately. Only a true miss defers composition by 200 ms.
There is no startup generation, prefetch, external command or runtime network use.

## State and priority

`MetadataState` is NotAttempted / Success / Partial / Failed. The optional
`retrorunScrape state="..." cover="original|generated|absent"` attributes extend
existing gamelist provenance. Legacy records remain readable. Failed artwork
requests retain real metadata and yield Partial, not a synthetic success.
Generated artwork never changes provider artwork counts or the missing-artwork
skip decision. Even a retained invalid original path remains eligible for repair.
A usable original/custom image always wins; scrape-all preserves it too. The
resolver reports Absent, Missing, Corrupt, Transient or Valid separately. A
transient read failure retains a previously loaded real cover. Generated artwork
has an explicit flag through the renderer. CoverReflection also applies to
synthetic covers following the later user request; it follows the existing
animation preference and clips to the displayed cover.
`Game::artworkOrigin` describes persisted scrape provenance; the resolved result
is authoritative for lazy covers and files that changed since metadata was read.

Library disk snapshots use `RRLIB002`, with identity/provenance fields included.
The optional helper `UPDATED 1` protocol line also refreshes unmatched/failed
records when their provenance or fallback was updated; no-op skips stay unchanged.
Old disposable snapshots are rejected and rebuilt; personal gamelists, favorites,
activity and multidisc grouping retain their existing formats and behavior.

## Deterministic schema

FNV-1a 64 is implemented explicitly: offset 14695981039346656037, prime
1099511628211, unsigned wrapping multiplication. Fixed vectors: empty string
`cbf29ce484222325`, ASCII `a` `af63dc4c8601ec8c`. Hex is lowercase, 16 digits.
Serialization begins with `rr-cover-v1`; each UTF-8 field is encoded as
`:<decimal byte length>:<bytes>`. There is no locale-dependent conversion.
Normalization trims/collapses ASCII space/tab/CR/LF and lowercases ASCII A–Z;
other UTF-8 bytes, punctuation, region tags and numbers remain unchanged.

The visual seed has normalized canonical system ID and effective title. Title
uses nonblank metadata, then the filename stem, then translated “Unknown game”.
Separate domain fields select palette, sticker, sticker-angle and title-angle.
The record path, mount, collection, sort position and clock never affect style.
The cache identity additionally includes system, the configured ROM-root identity
(before scan-path expansion), relative record path, exact title/system caption,
output dimensions, generator **3** / palette **1**, the FreeType version, and content fingerprints of
the resolved logo, font, derivative manifest and selected sticker. Moving or
changing the configured root can create a different cache entry without changing
the visual style. No ROM hashing or multidisc reidentification is introduced.
Pixel-affecting changes must bump the generator/palette version.

Theme paths/overrides are copied on selection or theme changes; the scraper
receives the same roots, overrides and font through argv (no shell). Logo lookup
uses the existing `icons/systems/<canonical ID>.png` theme resolver, not console
illustrations. Content-identical assets at different paths share a pixel key.
Theme preferences unrelated to these assets do not enter the key.

## Rendering and resources

Prepared runtime files live in `resources/themes/default/no-cover`; existing
full-theme packaging includes them, and the autonomous scraper has explicit
install rules. Integrating the standalone scraper into an OS recipe also requires
SDL2, SDL2_image and FreeType build dependencies; no external OS recipe pins
are changed by this implementation. Supplied masters and both original checksum manifests are in
`assets/no-cover-stickers`. `preview.jpg` is not installed. To reprepare on an
asset workstation: `python3 tools/prepare-no-cover-stickers.py assets/no-cover-stickers`
(ImageMagick is build/preparation-only). CMake verifies derivative checksums.
The distributed Oxygen font retains its OFL. Custom theme fonts retain their
own coverage: unavailable glyphs use the font's missing-glyph representation,
matching the rest of the UI; UTF-8 wrapping never slices continuation bytes.

Covers are opaque RGBA, long side 384 (hard limit 512), using 16 desaturated
colors. Logo 7–22%, sticker 29–66%, title 73–91%, 7% margins. Visible alpha bounds
are cropped once; rotation is inverse-mapped within the allotted region, so it
cannot overlap neighboring regions. Light logos get a dark neutral plate;
missing logos get the system name. The title is at most two lines, uses a
limited 32→28 pixel reduction in the output bucket, then ellipsis. Extreme
landscape labels use one readable line. No procedural grain is required.

The adopted original-cover aspect is persisted once per system/configured root
in a tiny atomic `shape-<hash>.txt` cache record. Collections and later restarts
reuse it even when their subset has no original cover. Without a reference the
existing square fallback remains; synthetic images never teach a new aspect.

## Worker, cache and invalidation

One process-wide worker and one replaceable pending selection; no neighboring
prefetch. In-flight matching requests share completion. A generation/ticket
check prevents obsolete results reaching a different selection. UI upload and
texture destruction happen on the UI thread. Shutdown cancels queued work and
joins the current job before decoder shutdown. Each CPU composition owns a
separate FreeType library/face; SDL_ttf globals/fonts are never shared with the
worker. PNG/JPEG decoders use call-local state. Mutable theme context is never
accessed by the worker.

`$XDG_CACHE_HOME/retrorun-launcher/covers`, otherwise
`$HOME/.cache/retrorun-launcher/covers`; without an absolute user cache location,
keep the old/in-memory visual. No `/storage` assumption. PNG names are hashes.
One cache-wide interprocess advisory lock coordinates scrape/UI publications;
waits are bounded to two seconds. Unique `mkstemp` files in the same directory
are renamed only after PNG encoding succeeds. Partial/corrupt entries are
ignored/repaired individually. Failures keep an in-memory surface; log messages
are rate limited, and failed work has a 60-second retry backoff.

CPU LRU: 8 MiB / at most 64 entries; the selected result has shared ownership
across eviction. The view owns one fallback texture; original texture entries
are bounded to eight. A two-second **update tick**, outside rendering, revalidates
resource/file fingerprints. It does not decode/compose unchanged entries. Theme
changes and completed scrape/refresh immediately invalidate worker generations
and negative texture caches. A stable frame draws ready textures only. Worker completion wakes the SDL
event queue. Cached PNG lookup has no write lock or generation delay; while
that short lookup is pending the previous complete frame is retained, so the
new selection and cached cover appear together. A true generation miss never
flashes the retired missing-image illustration.

Disk cleanup targets 64 MiB by last use, throttled to once per minute and run
under the publication lock, outside rendering. Decoded surfaces do not retain
open cache files, so unlink cannot invalidate a displayed image. During a large
batch the budget may temporarily be exceeded until the next cleanup. No full
cache metadata scan occurs on each menu opening.

## Verification

`vintage-cover-tests` covers deterministic fields, identities, title/size/logo
invalidation, RGBA/alpha bounds, corruption, unwritable cache, late original
arrival, debounce/cancellation, LRU ownership, 12 stickers, three aspect shapes,
Flat/Case and byte-identical artwork in Systems/Favorites/Activity. It exports
36 actual software-rendered 640×480 screenshots. `vintage-cover-processes`
checks fixed hash vectors and atomic cache publication across independent
processes. Scraper integration covers Partial/generated provenance, retry,
original replacement and network failures without discarding metadata.

`vintage-cover-benchmark SOURCE OUTPUT` measures cold composition, disk hits,
1000 rapid requests, resident memory and stable software-rendered frames.
Linux VM timings are software measurements, not RG351MP/KMS performance claims.
A physical test requires a separately coordinated installation; this feature
alone does not authorize a device restart, OS pin update or full image.
