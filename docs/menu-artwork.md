# Activity/Tools artwork and top-anchored section lists

The shared section list now follows the same composition in Systems, Activity
and Tools: white logos on the left, stable subtle selected row/red bar, selected
illustration in the right preview. Lists start at the existing content top,
independent of the number of rows; row sizing and visible capacity are retained.
Tabs, footer, position counter, navigation and entry actions stay unchanged.

## Supplied artwork

Eight lossless RGBA crops from the maintainer's 1774×887 PNG are retained under
the active native theme. No redraw, regeneration, resampling, recoloring or
thresholding of asset pixels was performed. Only alpha-zero outer margins were
trimmed. Source/crop/hash manifest: `assets/menu-blueprints/`. Reproduce using
`python3 tools/import-menu-blueprints.py` on a host with Pillow; no Python/Pillow
runtime dependency is added to the launcher or OS.

| Section | Existing entry ID | Theme asset |
| --- | --- | --- |
| Activity | auto-lastplayed | activity/auto-lastplayed/console.png |
| Activity | imageviewer | activity/imageviewer/console.png |
| Activity | auto-retroachievements | activity/auto-retroachievements/console.png |
| Tools | settings | tools/settings/console.png |
| Tools | about | tools/about/console.png |
| Tools | logs | tools/logs/console.png |
| Tools | scripts | tools/scripts/console.png |
| Tools | file-manager | tools/file-manager/console.png |

The supplied monitor illustration reads **SCREENSAVER**. That caption is
preserved and mapped to the existing Screenshots collection; the entry remains
Screenshots and still opens its gallery. No new screensaver action or menu
entry was introduced. All other captions match their current entries.

## Reuse and performance

`ConsoleArtwork::configure` accepts a theme section directory, defaulting to
`systems`. Activity and Tools each opt in lazily when first opened, so startup
does not parse their XML or load their illustrations. Both use the same bounded
XML format, preview fractions and two-entry texture cache as Systems. Missing
section configuration/artwork stays clean. Changing the section clears previous
cached names/textures; invalid section identifiers cannot escape the theme.
Each view retains at most two preview textures, each longest edge ≤512 pixels.
No filesystem reads, texture creation or alpha analysis occur on steady frames.

## Centering and fixed game-count baseline

Previously, Systems game count followed the final fitted image bottom, so
portrait/landscape art moved the label. It now uses the common preview-box
bottom plus theme spacing, producing the same text baseline for every system.
Activity/Tools have no game count and do not gain one.

On each texture load, the same alpha >16 convention as the existing logo cache
measures visible drawing bounds once. This computes an optical center only:
all source pixels, including faint lines outside those bounds, remain rendered.
Aspect fit uses symmetric extents around that anchor, ensuring the full texture
stays inside the unchanged preview bounds. No source drawing is cropped or
stretched; tiny sources remain unscaled above their native size. The optical
bounds travel with both cache entries and are reset with renderer/theme changes.

## Files and verification

Runtime changes: `src/ui/ConsoleArtwork.h`, `SystemListView.{h,cpp}`,
`src/ui/ShellView.cpp` and the lazy Activity initialization in
`src/app/Application.cpp`. Assets/config/notices under
`resources/themes/default/activity` and `tools`; source/manifest/importer;
`tests/ConsoleArtworkTests.cpp`, `tests/SystemListViewTests.cpp` and docs/checklist.

Linux native build and **41/41 tests pass (16.75 s)**. Tests check section
namespace isolation, existing cache/alias/miss behavior, top alignment shared
across lists at 320×240/640×480/1280×720, visible-center handling of transparent
padding with a faint outlier, and identical game-count pixels across five
system aspect ratios. All eight Activity/Tools selections and current console
illustrations have real 640×480 SDL screenshots; compositions inspected include
Last Played, Achievements, Settings and portrait Game Boy. The RG351MP SDK build
uses the existing toolchain, with no new dependency.

On hardware: open Activity and Tools, browse every entry, then return to Systems
and compare Game Boy/Mega Drive/PlayStation. Verify top-aligned rows, white
logos/red bar, matching illustration, stable count baseline and normal entry
navigation. Final physical acceptance and matched timing measurements remain
separate from automated rendering tests. No automatic commit or push.
