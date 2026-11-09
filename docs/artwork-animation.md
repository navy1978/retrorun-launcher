# Technical artwork animation

`ArtworkAnimator` is a presentation-only, header-only state machine used by
`ConsoleArtwork`: Disabled → Acquire → Idle. It owns no textures, files, fonts,
threads or callbacks. A selection change immediately replaces the old animation.
Only the visible selected illustration advances. Covered screens, transitions
and standby pause it without consuming hidden wall time on resume.

## Approved generic effects

- Acquisition: 220 ms, dim-to-visible reveal in three horizontal bands.
- Breathing: smooth 88–100% texture alpha over 3.2 seconds.
- Scan: each 6.5-second cycle independently has a 50% chance of scanning.
  An accepted pass lasts 0.9 seconds after the existing 5.6-second pause.
  At the reference preview size the line is two pixels thick, with a short
  trail. Additive normalized theme-focus color avoids darkening bright strokes.

Systems, Activity, Extra and Tools use the same illustration effects. The SD
card assets use the previously accepted original PNGs.

## Optional profiles

The existing section `console-artwork.xml` accepts entries such as:

```xml
<animation name="logs" profile="logs"/>
```

Names identify existing artwork assets; no screen-specific rendering branches
are necessary. Missing/unknown profiles fall back to generic animation. Existing
themes without profile entries remain compatible. Systems use generic effects.

The default theme maps these profile names:

| Profile | Extra effect |
| --- | --- |
| default, last-played | Generic effects only |
| settings | A narrow reflection sweeping over the existing drawing |
| about | A brief double brightness pulse on the existing drawing |
| screenshots | Brief local 6% exposure lift |
| achievements | Two tiny points using the theme's exact active/Favorites color |
| diagnostic | Four sequential test markers |
| logs | Three small moving line segments |
| scripts | A short terminal cursor |
| files | Three gently shifting blocks |
| backup | One transfer packet alternating direction between cycles |

Extras use an 18-second cycle with deterministic profile offsets, subject to the exclusive effect slot. Profile details stay visible for two seconds per cycle.
Markers use a scaled 3–5 px size and a corner HUD to remain legible over the wire
drawing. Settings and About use small stationary detail cues.
Geometry follows cached visible bounds; no approved PNG is altered or segmented.

## Random TV disturbance

A local xorshift generator is seeded once per animator. Random decisions occur
only on selection/cycle boundaries or a disturbance event, never every rendered
frame. Tests inject fixed seeds. Each scan cycle flips one 50% coin; skipped
cycles request no scan frames.

The original 180-ms TV disturbance is retained: three 5–12 px bands of the
original drawing shift horizontally by 3–7 px and reverse halfway through.
The original is drawn in segments so the displaced bands create a visible tear,
rather than a faint ghost. Disturbances are considered at random 10–22-second
intervals. Drawing stays clipped to the preview and restores SDL state.

Scan, disturbance and profile detail share one exclusive effect slot. Competing
starts are dropped, never queued. Custom details last two seconds at most once
per 18-second cycle (first opportunity around 9–12 seconds, depending on profile),
instead of every 5.3 seconds. Common scan timing remains unchanged. Acquisition
and subtle brightness breathing retain their existing timing.

The left list sweep is one-shot per selection. Systems/menu rows retain their
immediate 300-ms translucent white arrow cue without a second delayed sweep.
Generic rows/game selection perform at most one delayed light pass per selection.
TATE systems show a cached text badge beside the left logo and above the right
illustration, using the existing theme colors and aspect-preserving layout.

## Setting

Tools → Settings → Theme → **UI Animations** (Italian: Animazioni illustrazioni)
controls all technical artwork effects. `uiAnimations` persists through the
existing atomic launcher.xml settings mechanism and defaults ON when absent.
The existing Animations preference continues to control transitions, toasts,
dialogs and volume independently. ON uses the existing gold enabled indicator;
OFF has no enabled check. A failed save does not change the applied preference.
OFF uses the exact original static texture-rendering path.

## Rendering and performance

ConsoleArtwork retains its two-texture cache, miss cache, cached alpha/optical
bounds and aspect-fit geometry. No per-frame decoding, filesystem access,
texture creation, pixel analysis or font rasterization is introduced. Themes
provide focus and status colors; no duplicate gold is defined.

Acquisition adds at most three clipped texture copies. Idle uses the ordinary
artwork copy and a few SDL rectangles; Screenshots adds one low-alpha texture
copy briefly. The renderer clip intersects the prior clip and preview region.
Texture modulation/blending and renderer color/blending/clipping are restored,
including early-return paths.

The normal SDL update loop supplies delta time, clamped to 100 ms. Existing
TextMotion deadlines request 16-ms frames during acquisition/scans/profile
windows and 50-ms frames during quiet breathing. No permanent busy 60-FPS loop,
extra thread, shader or render target is used. Animation does not reset the
screensaver timer. Disabled artwork requests no animation frames.

## Files

Created: `src/ui/ArtworkAnimator.h`, `tests/ArtworkAnimatorTests.cpp`,
`tests/ApplicationArtworkAnimationTests.py`, `tools/ArtworkAnimationPreview.cpp`,
and this document.

Integration: ConsoleArtwork.h, SystemListView.h/.cpp, ShellView.h,
Application.cpp, LauncherSettings.h/.cpp, OptionsMenu.h/.cpp, CMakeLists.txt,
Italian catalog, and the default Activity/Tools console-artwork.xml files.
Tests cover configuration, menus, cached artwork and real application behavior.
Existing static UI fixtures explicitly disable the new independent preference.

## Verification

Native Linux and ARM/RK3326 GUI builds passed. Initial full regression checks
were followed by focused checks after the final visual adjustments. The final
six-test set passed, covering settings, menus, cached console artwork, animator,
real application behavior and native-theme switching.

Tests verify frame-independent timing, bounded random scan/glitch intervals,
rapid selection replacement, actual displaced wire pixels, clipping, SDL-state
restoration, theme status colors and pixel-identical OFF output. Configuration
checks cover independent default-ON persistence and the dedicated menu action.
Real 640×480 application tests toggle, reopen and persist the setting without
changing unrelated preferences, and verify modal pause/resume and navigation.
Cached-artwork tests remove loaded PNGs to verify reuse and compare XML-selected
profiles with the generic fallback.

The BUILD_TESTING-only preview tool exports actual 640×480 Tools frames.
Software selected-art draw measurements are approximately 0.19 ms static and
animated, within measurement noise; these do not establish whole-launcher CPU,
RK3326 frame rate or battery consumption.

The final appearance was installed and accepted by the maintainer on the physical
RG351MP. Hardware performance/autonomy measurement remains separate work.


## Selected game covers

Systems game lists, Favorites and Activity game collections share the same
optional white diagonal cover glint. It uses the actual fitted cover rectangle,
including Case style, and leaves missing-artwork placeholders static. A first
pause of 3–8 seconds, later pauses of 6–16 seconds and a duration of 1.2–2 seconds
vary locally without filesystem/network access or texture allocation. Hidden
views pause; changing selection restarts the wait; UI Animations OFF is static.

The effect restores the SDL clip, blend mode and draw color. Software-renderer
tests verify that only cover pixels change, navigation remains unchanged and
portrait covers avoid overlapping scan-line artifacts. These checks do not
establish physical RG351MP appearance, frame rate or battery impact.
