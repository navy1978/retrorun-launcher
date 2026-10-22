# UI consistency refinement — 2026-10-22

This refinement follows launcher e393014 and includes the new navigation grammar. Left/Right tabs, Up/Down lists, L1/R1 pages and reset-on-tab-exit
remain unchanged. No launch, scan, scrape, metadata or core policy is changed.

## Audit and implementation

The native theme already had ThemeColors, MenuItemVisualState, cached text,
QuickOverlayLayout, shared SystemListView and a bounded two-texture console
artwork cache. The inconsistencies came from duplicated literal styling, three
menu font sizes, notification text borrowing the smaller footer font, unconditional
boolean checkmarks, differently prepared menu wordmarks, and illustration fitting
that still included transparent source extents.

UiStyle.h consolidates existing text roles (heading24, menu20, secondary17,
footer14 and log16), panel/list drawing and progress primitives. QuickOverlayLayout
now supplies the shared panel bounds as well as row/value/icon geometry. Compact
Settings, Quick Menu, Quick Info, About and Log menus use these rules; long
information/credits/log content keeps its existing scrolling viewport.

ThemeColors adds defaults for the existing charcoal background, subtle selected
row, transient panel and neutral progress track. Focus stays the existing red
#C30019; warning/error headings reuse existing #E6001E; status stays the exact
Favorites gold #FFCD40. No separate gold was introduced. Palette setters and
cached text invalidation support replacing native palette values; defaults keep
older callers compatible. This is not a new XML theme loader or selectable theme
catalogue. Full EmulationStation compatibility remains outside this change.

## State representation

Focus and applied state remain independent. The existing primitive gold check
continues to mark applied language, transition, sleep and timezone choices.
Moving a cursor does not acknowledge or save a setting.

All boolean rows in the existing Settings/Theme menus and legacy animation row
now distinguish enabled from disabled: ON is gold with a check; OFF is muted gray
without a check. The indicator gutter remains stable. Log-file logging uses the
same enabled/neutral value distinction. Known configured nonboolean values remain
gold; navigation entries have a muted chevron instead of an applied-state check.

Favorites retain their gold stars and normal red game-list focus. Quick Info keeps
four real values and its existing five-second open-only sampling. Battery fill and
percentage are gold normally, red at critical <=5% while not charging; unknown
battery information does not manufacture a bar. Charging text remains separate.

## Systems, Activity and Tools

The same SystemListView still owns list margins, row sizing, accent and selection.
The selected dark background now ends in a right-pointing tip, while keeping the
red left bar. The triangle uses at most sixteen short SDL lines; no shader or
new asset is required. Top tabs, footer placement and input ownership are preserved.

IllustrationLayout.h fits cached visible/optical bounds to the existing common
right-hand theme viewport. Only completely transparent outer padding is omitted.
Faint real pixels are retained, and symmetric extents around the visible optical
center keep them inside the viewport. A common optical area target balances wide,
square and tall illustrations; aspect ratio is preserved and small sources are
not excessively enlarged. Cropping/downsampling occurs in the loader, with a
512-pixel maximum texture side. Source PNGs are not rewritten. Bounds and the
final destination geometry are cached until artwork or viewport changes.

The eight LEFT-HAND Activity/Tools wordmarks were regenerated using the existing
SVG/font preparation tool and Changa One Italic. They share a 240x44 SVG canvas,
768x141 RGBA output, 22-unit icon box, 5-unit gap and one 18.7-unit capital scale.
RetroAchievements wraps into two lines rather than shrinking its letters. The
other labels remain on one line. New Activity symbols are original geometric
SVG paths; Settings retains the attributed upstream gear. Font and source
licenses remain in the theme and output/source hashes are updated.

Activity and Tools opt into uniform wordmark reference sizing through their
existing console-artwork XML: uniformLogos, uniformLogoWidth, uniformLogoHeight.
Source alpha padding does not affect the visible left anchor. Generic fallback
bounds also prevent an unexpected logo from overflowing its row. Systems retain
their existing optical console-logo normalization. No per-system rendering branch
or runtime SVG/font conversion was introduced. The upstream importer now preserves
these explicitly tracked SVG overrides on regeneration.

The RIGHT-HAND red illustrations, including their embedded captions, are the
original files. Only their generic cached fitting changed; they were not redrawn.

## Transient overlays

Volume stays temporary on the left; notifications stay temporary on the right,
above the unchanged footer and in nonoverlapping lanes. Both use a neutral dark
panel, understated border and thin semantic top accent. Informational/success
notifications use gold and a compact check; errors use red and an exclamation.
Notification typography is secondary17 instead of the footer14 font.

Volume uses a white icon, neutral track, gold fill and white percentage. Zero
volume has an explicit slash and empty track. Volume/battery share the same
progress renderer. Their existing durations, triggers, 180 ms cubic slide and
animation setting are preserved. No polling, thread, service or dependency was
added. SDL textures are reused and only rebuilt for content/palette/renderer changes.

## Main files

- Theme/rendering: ThemeColors.h, UiStyle.h, MenuItemVisual.h (reused),
  QuickOverlayLayout.h, IllustrationLayout.h and ConsoleArtwork.h.
- Views: SystemListView, OptionsMenu, InfoMenu, LogMenu, ShellView, ControlHints,
  GameListView, VolumeOverlay and ActionToast; shared font roles also used in
  ScreenshotView and StatusBar. Application uses the existing palette background.
- Assets: assets/retrorun-tools SVGs/manifest; eight corresponding default-theme
  wordmark PNGs, existing source/provenance manifests and Activity/Tools XML.
- Preparation: prepare-tools-logos.py and import-art-book-water.py.
- Tests: OptionsMenuTests, InfoMenuTests, VolumeOverlayTests, ConsoleArtworkTests;
  existing SystemList/navigation/application regressions are retained.

## Verification and practical limits

Linux native build and full suite:45/45 passed. Tests cover independent applied
language/focus, OFF without gold/checks, ON while focused/unfocused, custom palette,
normal/critical/charging/unavailable battery, volume mute/levels/lifetime, overlay
lanes/motion, alpha padding/optical centering, cache misses/hits, renderer recreation
and idempotent shutdown. Existing rendering tests cover320x240,640x480 and1280x720.
The actual SDL executable still passes its1000-ROM-per-system navigation fixture.

The eight regenerated wordmarks were decoded and validated for common dimensions,
real alpha and source/output hashes. Existing 640x480 preview tooling was used to
inspect Tools, Activity, Settings and Quick Info. Synthetic battery and settings
states belong only to tests, not device configuration. The AArch64 GUI build also
passes. Final shared-panel adjustments also pass all six targeted UI/application regressions
(Options, Info, Logs, navigation, executable navigation and UI-audio/modal ownership).

The candidate was subsequently installed on RG351MP at the maintainer's request,
and the maintainer accepted its physical visual/control behavior on2026-10-22.
No new hardware performance measurement is claimed. No full OS image was built
or flashed.

The native palette/font roles remain code defaults with lightweight palette
injection. A complete data-driven theme typography catalogue is future work, as
is the already recorded legacy Slide/Fade-option cleanup after removing direct
horizontal system switching. Neither was expanded into this visual pass.

Build using the existing configured Linux/ARM build directories:

```sh
cmake --build <build-directory> -j4
cd <linux-native-build-directory>
ctest --output-on-failure
```

Host-only wordmark regeneration (fontTools/CairoSVG; no handheld dependencies):

```sh
python tools/prepare-tools-logos.py --font /path/to/ChangaOne-Italic.ttf
```

The maintainer authorized committing and publishing the accepted implementation.

## Subsequent device installation

At the maintainer's explicit request, the candidate was installed on RG351MP in
an isolated writable release directory. Binary and16bundlefile checksums verified;
startup reports KMSDRM640x480, service active with no automatic restarts. Changed
wordmarks/XML are local overrides; unchanged factory assets are symlinked. The
previous release and service configuration remain available for rollback. No ROM,
save or runtime change and no full image flash. The maintainer subsequently reported everything working and accepted the visual/
control refinements on2026-10-22. That acceptance is separate from the automated
startup checks and is not a measured performance benchmark.
