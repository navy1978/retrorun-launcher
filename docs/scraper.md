# On-demand Libretro scraper

START → Scrape current system → Choose missing/all updates the currently selected system.
The helper runs only when requested. B hides its progress while navigation stays
usable; reopen the scrape entry to see progress, or press A on progress to cancel.
Game launch/UI termination stops any active scrape. Refresh systems rechecks ROM
presence explicitly, without parsing metadata for every system at startup.

`retrorun-scraper` is a separate executable: HTTPS/OpenSSL dependencies are linked
only into the helper, not the GUI. Build it with the default
`-DRETRORUN_BUILD_SCRAPER=ON`, or disable it for an offline GUI-only build. Deploy
it beside the launcher and session helper, plus the prepared status PNG icons.

```sh
./build/retrorun-scraper --systems /absolute/path/es_systems.cfg --system gb
```

An optional `--cache DIRECTORY` overrides the provider cache, otherwise
`$XDG_CACHE_HOME/retrorun-launcher/scraper` or
`$HOME/.cache/retrorun-launcher/scraper` is used. No network access or database
parsing occurs during normal launcher startup/navigation.

## Identification and scope

The current provider reads the upstream RARCHDB/MessagePack format from
[Libretro Database](https://github.com/libretro/libretro-database), pinned to
commit `12c21cf79f1e20eff6ac68b80875816c717d0a7a`. The system database is downloaded
once and cached. Games requiring identification are hashed incrementally using SHA-1. Only a unique hash
match with compatible recorded size is accepted; conflicting names for the same
hash and unknown hashes are left unmatched. No automatic filename/fuzzy fallback
is used. Region/variant follows the actual matched ROM.

Supported systems are GB, GBC, GBA, NES, SNES, Mega Drive, Master System, Game Gear,
32X and Atari 2600, using raw files/extensions from the system configuration.
Headered or modified dumps on other systems may remain unmatched. Disc containers/serial extraction,
archive extraction and manual candidate selection are future work.

NES first uses the complete file's SHA-1 and size, since the pinned Libretro
database includes headered and headerless variants. If the full hash is absent,
a valid iNES/NES 2.0 file can also match by its PRG/CHR payload after the 16-byte
header. This fallback requires exactly the declared PRG/CHR sizes (including
NES 2.0 extended/exponent sizes), no trainer, no trailing bytes and no declared
miscellaneous ROMs. It never rewrites the ROM. Unknown/malformed layouts and
ambiguous hashes are not guessed. Exact whole-file matches remain usable even
for layouts outside the fallback's scope. ZIP extraction is not implemented;
use an extracted `.nes` file. The matched hash and `headerBytes` (0 or 16) are
recorded in `retrorunScrape` provenance. Use `--system nes` for the helper.

Complementary records sharing an exact hash are merged by field consensus.
Missing developer/genre/year can also be enriched within one system when the
canonical name, explicit region and byte size agree. Conflicting values are
not guessed; exact populated values take priority. Provenance records
`metadataPolicy="libretro-consensus-v1"` and contributing `metadataSha1` hashes.
Older policy entries are reverified once even in missing-only mode.

Only fields present in the source are written: canonical name, developer, genre
and release year. A year-only source stays year-only; no month/day is invented.
The inspected databases do not supply narrative descriptions. Existing user
descriptions are preserved; no narrative is generated. An empty description also
hides the DESCRIPTION section in the default theme.

Box art is requested first from
[Libretro Thumbnails](https://github.com/libretro-thumbnails/libretro-thumbnails),
with screenshots as a fallback for missing box art. PNGs are cached by ROM hash
and type in the system's images directory. Downloads require verified HTTPS,
bounded file sizes, PNG signature/dimensions and safe hash-based local filenames.
Cached databases/images allow repeated scraping offline. New artwork may need
network access; no account is required.

## Writes and cancellation

Metadata updates preserve play counts, favorites, descriptions and unknown XML
elements. The original XML is backed up once as `gamelist.xml.before-libretro`.
Updates use a temporary file, fsync and atomic rename; malformed XML and concurrent
metadata modifications cause refusal to overwrite. A per-system lock prevents
two scrapers from writing simultaneously. Cancellation leaves existing metadata
intact; already downloaded assets may remain cached. A scrape finishes by
reloading the currently displayed system and retaining the selected ROM.

Libretro Database data is CC-BY-SA-4.0; its source URL/commit is recorded in the
cache and matched entries. Thumbnail provenance remains Libretro Thumbnails;
artwork is downloaded on request and is not bundled in the launcher source.

## Pending: Dreamcast identification

The maintainer reports that Dreamcast scraping does not work. Dreamcast is not
in the current scraper's system-to-database mapping. Adding that mapping alone
is insufficient: disc/container identification (including CHD and multi-track
GDI where configured) must first be matched to the database's actual identifiers.
The NES extension also required validated header/payload handling; its cartridge
hash fallback cannot simply be reused for Dreamcast. Inspect the disc database
and representative formats, then add deterministic matching and fixtures before
enabling support. Keep unmatched games unchanged; do not guess by filename.


## Missing-only versus overwrite

Both START and X on a system ask before starting: Cancel (default), Only missing
games, or Overwrite found games. The helper accepts `--mode missing|all`, default
`missing`; the C++ provider keeps its existing all-mode default for direct users.
Missing mode fills absent metadata fields, preserves existing fields and valid
PNG artwork, and skips completed unchanged games before hashing or reading the
RDB. Completion requires Libretro SHA-1 provenance, a nonempty title, valid local
PNG artwork, and matching recorded ROM size/mtime. This is cache validation, not
a fresh integrity check: same-size edits preserving timestamps require all mode.
Legacy records receive one hash verification to establish size/mtime. Missing
or invalid artwork remains retryable; unknown games remain unmatched.

The result includes a skipped count. An all-skipped operation does not download
or parse the database, rewrite gamelist.xml, or invalidate/reload GUI library
data. Existing XML paths are indexed once per operation to avoid quadratic
matching. Fingerprint checks occur only during requested scraping. Overwrite mode
reidentifies every game and replaces source-supported fields; existing validated
downloads remain cached. Neither mode invents descriptions or changes personal
play counts/favorites. Atomic XML replacement and cancellation remain unchanged.

## Dreamcast CHD verification (2026-10-19)

The live Dreamcast game is a CHD v5. The pinned upstream
[Redump Dreamcast data](https://github.com/libretro/libretro-database/blob/12c21cf79f1e20eff6ac68b80875816c717d0a7a/metadat/redump/Sega%20-%20Dreamcast.dat)
identifies individual raw BIN tracks, not the compressed container. The CHD
header's digests are not those track hashes. The target currently has neither
chdman nor a standalone libchdr library. Adding a mapping or guessing from the
filename would not identify this game correctly. Dreamcast remains unsupported
by this scraper candidate.

Next: evaluate a pinned small CHD reader linked only to the on-demand scraper,
read validated track boundaries and hash matching data tracks incrementally,
or use a verified disc serial with explicit rejection of ambiguous variants.
Inspect licensing/build footprint, malformed/parented CHDs, cancellation, bounded
memory and real CHD/GDI fixtures before enabling Dreamcast. The GUI must not
link a CHD decoder or perform disc scanning during startup/navigation.


See [the source-field audit](scraper-fields.md) for current importer fields,
extra fields per system and the tested NES variants' missing developer/genre.
