# Cover case and Systems visual trial

This increment is a review candidate, separate from the previously accepted
context/tools package. No navigation or launch behavior changes.

## Integration

`FramedImage.h` already owns both artwork fit and the procedural missing-cover
state. `GameListView` caches loaded textures and same-system fallback shapes;
metadata starts eight pixels below the rectangle returned by `FramedImage`.
The old frame expanded artwork by two pixels. Flat retains that code path and
its pixels exactly.

Case reserves a small margin inside the existing available artwork region,
then runs the same aspect-preserving fit for real images and reference-shaped
fallbacks. It returns the complete case rectangle, so metadata follows the case
bottom. Show Metadata uses the same component. Screenshots retain Flat.

`ResponsiveCase.h` owns a 24×24 transparent procedural nine-patch atlas, created
lazily once per component/renderer. Corners remain square with uniform scaling;
edge thickness is preserved while edges extend along their length. The center
is not drawn. A restrained edge highlight and two-pixel offset alpha shadow
avoid blur, shaders and image processing. Thickness uses viewport height,
clamped to 2–8 pixels. Tiny regions simplify to unframed content.
Geometry is retained until the final picture rectangle/thickness changes.
There are eight texture copies per visible case, no per-frame allocations,
filesystem reads or texture creation. Renderer teardown clears the cache before
SDL shutdown. Artwork textures/files remain untouched.

`CoverCaseTheme` supplies edge/highlight colors, reference thickness and shadow;
`FramedImage::setCaseTheme` invalidates the atlas when this style changes.
This is a rendering style, not a second theme file format. The project still
has one built-in native theme; a future theme loader can supply these values.
No ES adapter, theme selector or extra runtime dependency is introduced.

Tools → Settings → Theme → Game Cover Style toggles Flat/Case. The existing
atomic `launcher.xml` persistence stores `<coverStyle>flat</coverStyle>` or
`case`. Missing settings default to Flat; invalid values are rejected.
Settings reach Systems game lists, Favorites, Last Played and Show Metadata
without rescanning or recreating the game index.

## Systems composition

`ShellView` keeps the same four navigation cells/labels and L1/R1 behavior,
replacing tab boxes with muted inactive text and a red active underline.
`SystemListView` keeps row capacity, centering, selection and counters. Inactive
rows use the continuous page background. Selection uses a restrained charcoal
row and a red left accent. Activity and Tools share this existing component.

PNG logos are decoded once when entering one of the six bounded cache slots.
Visible alpha bounds are measured once, then a generic target-area fit balances
optical size within the row. Aspect ratio is preserved, without system-specific
scale rules. Selected artwork receives a small prominence increase when the
row permits it. Surfaces are freed after texture creation; failed loads remain
cached. The seven main logos inspected have no excessive transparent margins;
cropping also accommodates future theme assets.

## Files

- Rendering: `src/ui/ResponsiveCase.h`, `FramedImage.h`, `GameListView.h`,
  `InfoMenu.h`, `SystemListView.{h,cpp}`, `ShellView.cpp`.
- Settings/UI wiring: `src/model/ThemeOptions.h`,
  `src/config/LauncherSettings.{h,cpp}`, `src/ui/OptionsMenu.{h,cpp}`,
  `src/app/Application.cpp`, `po/it.po`.
- Verification: existing game-list, system-list, navigation, options and settings
  tests; `CMakeLists.txt` adds the real shell/footer to the Systems preview test.

## Verification and manual review

Linux native and RG351MP SDK builds use the existing build directories:

```sh
cmake --build build-native-session -j4
(cd build-native-session && ctest --output-on-failure)
cmake --build rg351mp-sdk/launcher-build -j4
```

Use the existing SDK toolchain/configuration; the native test environment needs
its installed SDL2 dependencies and module-audio library search path.

Tests compare Flat with legacy pixels; exercise tall, portrait, square and wide
artwork, 2×3 and 2048×1024 sources, fallback parity, frame/shadow containment,
rapid style/shape changes, style invalidation and restored Flat pixels. Existing
missing/invalid/corrupted-image tests remain. Resize checks cover 320×240,
640×480 and 1280×720; tab checks cover all four active positions. Captured
640×480 compositions are reviewed with the actual renderer.

On RG351MP:

1. Browse Systems and all four tabs with L1/R1. Check first/middle/last selection,
   readable logos, games count above and position below; B at root stays put.
2. Open a game list. Compare Theme → Game Cover Style Flat and Case; try both
   real and missing covers and different systems. Check metadata directly below
   the visible case, and Show Metadata/expanded artwork.
3. Check Favorites and Last Played; toggle Metadata OFF/ON. Launch/quit a game
   and verify the original section/game and artwork remain selected.
4. Restart the launcher and verify the chosen cover style persists.

The accepted executable is backed up before the trial installation. No SD flash
or full OS rebuild is required. Hardware visual acceptance and matched runtime
cost measurements remain separate from software-renderer tests/build success.

## Left content column refinement

The shared Systems/Activity/Tools logo list now left-aligns visible artwork.
Horizontal anchors derive from the existing viewport margin (`max(16, width/12)`),
the selection bar width (`clamp(width/128, 2, 8)`) and a gap of
`max(8, small-font-height/2)`. At 640×480 with the current font these are
53 px for the bar, 5 px bar width, 10 px gap and 68 px for visible logo content.
Text fallbacks use the same left anchor. Tabs, footer, centered position counter,
row height, optical sizing, navigation and asset loading remain as before.

The existing cached alpha source bounds already remove transparent padding;
no additional loading, texture creation or pixel scan is introduced. The
selected background keeps its stable full content width and uses slightly
less contrast (25/24/29). Games count moves to the upper-right content edge,
with reduced opacity as secondary information. No new theme properties are
necessary, and no future contextual fields are added.

Files changed for this refinement: `src/ui/SystemListView.cpp`,
`tests/SystemListViewTests.cpp`, this report and the checklist. Earlier cover-case
files remain part of the preceding uncommitted trial.

Linux targeted navigation/SystemListView tests pass (2/2, 0.35 s), as do native
and RG351MP SDK builds. Pixel tests verify the visible left edge across GBA,
PlayStation, Mega Drive, NES, Dreamcast, Activity and Tools at 320×240, 640×480
and 1280×720. Two temporary PNGs with identical visible content but different
transparent padding must produce identical rendered pixels. Removing the
fixture files after first render also verifies the existing texture cache.
640×480 Systems/Activity/Tools previews were inspected. Physical review of the
installed RG351MP candidate remains with the maintainer. No automatic commit/push.
