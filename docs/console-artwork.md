# Optional Systems console artwork

The native theme can display a selected console illustration alongside the
existing left-aligned logo list. Activity, Tools, Favorites, tabs, footer,
controller mappings, ROM scanning and the game-launch pipeline are unchanged.

## Assets and mapping

Default artwork lives at:

```
resources/themes/default/systems/megadrive/console.png
resources/themes/default/systems/gba/console.png
resources/themes/default/systems/console-artwork.xml
```

Resolution uses `System.name`, the actual `<name>` from `es_systems.cfg`, not
`fullName`. The OS catalog uses `megadrive`. The default XML currently needs no aliases; a configured alias can be added
there without changing the renderer. There are no renderer conditions
for particular systems. Adding another illustration requires only
`systems/<configured-id>/console.png` in the theme, then a launcher restart
(or normal renderer/cache invalidation). No C++ change is needed.

The current set is imported losslessly from the maintainer's 24-drawing PNG
sheet. It replaces the earlier individual Mega Drive/GBA cleanup variants.
No drawing was regenerated/redrawn in this import. Exact mapping, source
provenance, missing configured systems and crop verification are documented
in [the current catalog](console-artwork-catalog.md).

## Native-theme properties

`console-artwork.xml` is an optional, bounded XML resource parsed once through
the existing pugixml dependency. It is not a general theme engine. Missing,
invalid or disabled configuration keeps the plain list. Only the main Systems
view opts into this resource; the shared Activity/Tools list does not.

```xml
<consoleArtwork enabled="true" x="0.52" y="0.20"
                width="0.40" height="0.54" opacity="240" spacing="0.025">
  <textColor r="145" g="145" b="150"/>
  <alias name="genesis" system="megadrive"/>
</consoleArtwork>
```

Coordinates and spacing are viewport fractions, clamped to the existing
content/footer region. The same maximum preview bounds fit portrait or
landscape images; the image is centered and its aspect ratio preserved.
The left logo column retains optical normalization with an additional width
limit preventing overlap with the preview. Its selected highlight remains
stable at the left-region width for all systems, including missing art.

Games count appears once beneath the actual illustration, or in the quiet
right context region when no image exists. The previous upper-right count is
not drawn when the panel is enabled. Manufacturer/year are omitted because
`System` does not expose authoritative values for them.

## Cache and missing artwork

`ConsoleArtwork` follows the existing SDL_image/renderer-owned texture pattern:
load lazily on a selection change, remember failures, clear with the view's
renderer cache. It retains the two most recently used successful preview textures. Longest edge
is capped at 512 pixels before creating the cached GPU texture; the decoded
source surface is temporary. Missing IDs are cached (bounded to 128). Returning
from a missing system to the last successful illustration avoids reloading it.
Switching between either retained illustration reuses its texture. A third
available illustration replaces the least recently used of the two entries.

There is no per-frame decoding, filesystem access, alpha scan, texture creation,
shader, animation, recoloring or download. An unavailable/invalid image leaves
the panel clean, with no broken-image placeholder or warning. The renderer's
normal alpha blending reveals the page background.

## Files and verification

Runtime changes: `src/ui/ConsoleArtwork.h`, `SystemListView.{h,cpp}` and one
Systems-only configuration call in `src/app/Application.cpp`.
Theme assets: the optional XML, Mega Drive PNG and provenance notice.
`CMakeLists.txt` links the already present pugixml library to affected tests and
registers `tests/ConsoleArtworkTests.cpp`; `tests/SystemListViewTests.cpp` adds
the real 640×480 composition/switching preview. Documentation/checklist updated.
No dependency or OS service was added.

Native Linux: all 41 tests passed (16.51 s). RG351MP SDK build passed.
Console tests cover transparent interiors, landscape/portrait fit, alias
resolution, containment, absent artwork, cached misses, return to a cached image,
unsafe identifiers, disabled/invalid theme data and bounded configuration.
The Systems integration test renders a 640×480 screenshot, switches between
available/missing illustrations and checks stable repeated rendering. Existing
alignment, tab, footer, navigation and other launcher tests continue to pass.

The 640×480 SDL screenshot is inspected before installing the candidate. Final
physical appearance on RG351MP remains a maintainer check; no frame-time or
cold-boot improvement is claimed. No commit/push is performed for this trial.

## GBA artwork / selected-logo tint refinement

`gba` is the actual configured identifier verified in the OS catalog. Its new
PNG uses the same theme path/loader/fit as Mega Drive; no system-specific C++
condition was added. The selected cleaned raster has genuine alpha, a close
safe transparent margin and no opaque background. Both supplied/candidate images
were inspected, then the chosen asset was reviewed in the 640×480 SDL composite.
No source logo was altered, duplicated or recolored on disk.

Systems-only logo presentation uses the existing `ThemeColors.heading` red
accent. `SystemListView::setThemeColors` accepts a replacement native palette.
Each logo draw explicitly sets SDL texture modulation to that accent for the
selected logo, or white (255/255/255) otherwise, and restores white immediately
after drawing. The text fallback follows the same palette. Activity/Tools list
instances do not enable this Systems presentation, so their visuals stay put.
Bar, tabs/footer, game-count placement and controller behavior are preserved.

The bounded preview cache now retains two recent successful illustrations,
with the same 512-pixel limit per texture and cached misses. This prevents
repeated decoding when alternating GBA/Mega Drive. Source surfaces remain
temporary. Tiny source images are never enlarged beyond their source size.
There is no per-frame pixel recoloring, texture allocation or filesystem read.

Files changed for this increment: `src/ui/SystemListView.{h,cpp}`,
`src/ui/ConsoleArtwork.h`, `resources/themes/default/systems/gba/console.png`
and its `SOURCE.md`, `tests/SystemListViewTests.cpp`,
`tests/ConsoleArtworkTests.cpp`, this document and the checklist.
The preceding uncommitted implementation remains separate in scope.

Linux targeted navigation/console/list tests: 3/3 pass (0.45 s). Pixel tests
repeatedly alternate GBA/Mega Drive, check red selected logos and white others,
change/restore theme color and verify stable output. Cache tests remove both
source PNGs after loading and still reproduce both images across eight
alternating pairs. The generated 640×480 screenshots were visually inspected:
alpha, outline fit, no footer/list/count overlap, current bar and tabs intact.
The RG351MP SDK build passed and the candidate was installed with a backup.
Physical appearance and any measured frame-time change still require device review.
No automatic commit or push.

### Latest presentation override

The maintainer subsequently requested white left-side logos again. Current
rendering explicitly sets neutral SDL texture modulation on every logo, selected
or inactive, and uses normal text color for fallbacks. The red bar and artwork
remain. This supersedes the selected-logo tint behavior described above.
The corrected Mega Drive and new Arcade asset use the existing preview loader;
see the [current catalog](console-artwork-catalog.md) for source/alpha processing.

### Shared menu-artwork / count-baseline follow-up

Activity and Tools now opt into the same renderer using their own section asset
directories. All three section lists start at the content top. Console preview
centering uses cached visible bounds while retaining all pixels; Systems count
now stays under the fixed preview box, superseding the artwork-bottom placement
above. See [menu artwork](menu-artwork.md) for mappings, bounds and verification.
