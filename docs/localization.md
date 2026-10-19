# Launcher localization

English is the default, independent of the operating system locale. Choose
**Tools → Settings → Language → Italiano** for Italian, or **English** to switch back.
`language` is saved atomically in `launcher.xml` beside `es_systems.cfg` while
preserving other settings. Unsupported saved languages fall back to English.
Missing/corrupt catalogs at startup also leave the launcher usable in English.
A failed interactive change leaves the previous language active and displays
the existing action error screen.

Changing language updates cached labels in place. It does not scan ROMs,
reparse metadata, reload artwork, change the current selection, or restart the
GUI. `B` closes the language picker without changing the setting. Language
choices use their native names so the user can recover from an unfamiliar UI.

## Catalogs and runtime

Translations use standard GNU gettext PO/MO files. `po/it.po` is compiled by
GNU `msgfmt --check --no-hash` into
`build/resources/locale/it/LC_MESSAGES/retrorun-launcher.mo`.
CMake rebuilds the catalog when its PO changes. The GUI searches once at startup
beside the executable, in the source-development resource location, then under
`/usr/share/retrorun-launcher/locale`.

GNU gettext's locale selection and runtime language switching were investigated
before choosing the runtime reader. The minimal firmware does not expose the
desktop locale tooling. A small bounded reader of the standard
[GNU MO format](https://www.gnu.org/software/gettext/manual/html_node/MO-Files.html)
keeps the launcher independent of installed system message locales and libintl.
It never changes `LC_NUMERIC` or other process locale categories. GNU gettext
tools are needed only on the build host; no translation daemon or new runtime
library is added to the console.

The reader supports revision-0, UTF-8 singular messages in either byte order;
files are limited to 256 KiB / 4096 entries. Invalid offsets, truncation,
duplicate IDs, plural/context entries and unsupported revisions are rejected.
Missing/empty translations use the English message ID. Catalog contents are
loaded only at startup or explicit language changes. Sorted cached lookups
allocate nothing. SDL text textures remain cached as before.

This first increment covers tabs, Tools, the language picker, options and
confirmations, game metadata labels, empty states, navigation hints and compact
Quick Info labels/status. Game metadata, system names, upstream credits,
detailed backend diagnostics and scraper progress remain their source text.
Plural/context APIs and translating the remaining backend messages are later
increments; do not encode plural forms into singular messages.

## Build and test

```sh
# macOS build dependency, in addition to the normal SDL/pugixml dependencies
brew install gettext
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build -j4
ctest --test-dir build --output-on-failure
```

On Debian/Ubuntu install `gettext`. For an SDK with its own host tools, CMake
also checks `${RETRORUN_SDK}/bin`; an explicit
`-DRETRORUN_MSGFMT=/absolute/path/to/host/msgfmt` overrides discovery. Never run
a target-architecture `msgfmt` on an incompatible build host.

For another language, add `po/<id>.po` and one ID/native-name entry in
`Messages::languages()`. CMake discovers PO files automatically; the language
picker and settings validation use that registry without changing UI logic.
All UI strings belong in catalogs; `tr()` accepts an English message ID.

When packaging the next OS source snapshot, include `src/i18n` and `po`, ensure
GNU `gettext:host` is available, and install the **compiled build directory**
`resources/locale` under `/usr/share/retrorun-launcher/locale`. The current
older OS source archive has not been replaced by this storage-only candidate.

Automated checks cover both MO byte orders, malformed bounds, fallback,
repeated switches, numeric-locale preservation, atomic settings persistence,
the language picker and live cached shell-label replacement. On the handheld,
also check accented characters, readable scaled labels, cancel/back, persistence
after launcher restart and language retention after a normal game exit.
