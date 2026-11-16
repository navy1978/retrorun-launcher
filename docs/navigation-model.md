# Navigation grammar and status accent — 2026-10-21

Implemented after launcher e393014, RetroRun 9a71480 and RetroRun OS fa8ea0f4.
The maintainer accepted navigation and the subsequent UI refinements together
on RG351MP on2026-10-22.

The maintainer's latest clarification supersedes the earlier per-tab bookmark
requirement: leaving a tab resets its browsing hierarchy and selection. Loaded
library data and artwork caches remain available. Launch/return checkpoints are
unchanged; the reset happens only on an explicit tab change.

## Input and ownership

- Up/Down: ordinary row navigation, retaining existing single-row wrapping.
- Left/Right: previous/next main tab, with existing wrap at the endpoints.
  This includes Systems while displaying a game list, and Activity's screenshot
  gallery. Screenshots use Up/Down for image navigation in both sizes.
- A: enter/open/confirm. B: return to the parent; Systems root remains a no-op.
- L1/R1 (keyboard PageUp/PageDown): page up/down in supported lists. They never
  change tabs or switch directly between systems. Short root logo menus do not
  advertise shoulders or assign another action to them.
- START/SELECT: existing mutually exclusive Quick Menu/Quick Info behavior.
- Modal ownership comes first in Application::handleKey: logs, information and
  options consume input before the normal tab dispatcher. Confirmation choices
  and brightness retain horizontal controls; timezone lists now page with
  shoulders instead of a separate ten-entry horizontal jump.
- Existing log L2/R2 paging and modal Left/Right older/newer actions remain.

Controller shoulders still map into the shared keyboard dispatcher; there is no
second controller routing system. NavigationRepeat retains its 350 ms initial
hold delay and 110 ms subsequent repeats, release/conflict/clock-wrap behavior.
Shoulder holds now page lists rather than repeatedly selecting tabs. A/B actions
never auto-repeat. Left/Right tab switches use normal discrete presses.

## Reset policy and cached data

Application::switchSection centrally resets the tab being left:

- Systems: system list, first system, first game and cleared browsing bookmarks.
- Favorites: first game.
- Activity: collection list, first collection, first recent game, collapsed gallery
  with first screenshot selected.
- Tools: first tool.

No library invalidation, XML reparse or texture-cache flush is added to tab changes.
Favorites/Recent retain their existing dirty-flag rebuild policy; screenshot
selection reset releases an obsolete image only when the selected image changes.
The next selected image is loaded through the existing lazy path. System counts
reuse the existing cached counts. These are UI state operations, not OS services.

## Paging

ListPaging.h supplies one clamped index operation, with a widened intermediate to
avoid overflow. GameListView::page uses the same gameListWindow calculation as
rendering, including font height, footer and optional description space. At
640x480 with the current Linux font this is eleven rows without a description,
eight with one. The rendered row count, not those example numbers, drives paging.

Game lists, Favorites and Last Played share this method. OptionsMenu::pageList
uses the existing overlay geometry for Settings, File Manager/other selectable
utility lists, recognized extensions and timezone lists. Utility/timezone views
have at most six rows; Settings uses its actual fitted count. Small language and
confirmation pickers do not page. First/last pages clamp instead of wrapping.
A page moves the selected index by the visible-row count; away from boundaries,
the existing centered window keeps the selected row in a comparable position.

Footer hints now describe horizontal Sections and shoulder Page where applicable.
The game footer retains Play, Options, Page, Back, Menu and Info. Existing shared
footer scaling keeps it within 640x480.

## Theme and status

ThemeColors::active remains the exact Favorites gold #FFCD40. Existing independent
MenuItemVisualState focused/active/enabled rendering is reused unchanged: red focus
and primitive gold checks can coexist. Existing indicators cover Language,
Transitions, Screensaver, timezone and saved UI/theme/date/time values. Language
uses the acknowledged current language; failed saves do not move the applied
indicator. No theme/core/audio-output selector is invented where none exists.

Quick Info retains its themed gold icons/battery, muted labels, white values and
critical-battery red. Favorites stars remain gold; achievements behavior is not
changed. Top tabs remain red-focused and console illustrations stay red; left
system logos remain white as previously accepted.

Default systems/console-artwork.xml opts into a short one-pixel horizontal status
separator with separator="true". ConsoleArtwork exposes that theme flag;
SystemListView draws it with colors_.active. Its length is one quarter of the
preview width; it is centered in the preview/info column, halfway through the
existing artwork/count spacing. Existing game-count coordinates do not move.
It renders only with valid console artwork. Older themes, Activity and Tools
leave the flag absent and retain their existing appearance. No new asset,
texture, filesystem work, shader, service or animation is introduced.

## Files and verification

Input/reset: Application.cpp/.h; list operations: GameListView.cpp/.h,
SystemListView.cpp/.h, ShellView.h, ScreenshotView.h, OptionsMenu.cpp/.h and
ListPaging.h; presentation: ControlHints.cpp, ConsoleArtwork.h and the default
systems console-artwork.xml. Tests extend GameListViewTests, OptionsMenuTests,
SystemListViewTests and the existing executable SDL event probe. CMake registers
ApplicationNavigationTests.py against that probe.

Linux full suite: 45/45 passed. The new real-executable test uses two synthetic
systems with 1000 empty ROM-named files each at 640x480: row changes, shoulder
paging, clamps, B hierarchy, tab changes from games, reset of Systems/Activity/
Tools, and Quick Info shortcut/input ownership. No ROM is executed. Rendering
hashes verify actual screen state; existing tests cover gold-applied settings,
Quick Info and multiple resolutions. Test fixtures are temporary and are never
installed on the console. Final Options/application-navigation and SystemListView themed-separator checks
also pass. The AArch64 GUI build passes. The candidate was activated on RG351MP
with no game running; service active, PID467, NRestarts0. The subsequent UI candidate was also installed; the maintainer accepted its
physical visual/control behavior on2026-10-22.

Build commands (Linux, dependencies configured normally):

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON
cmake --build build -j4
cd build
ctest --output-on-failure
```

## Optional tab transitions

The saved transition option is now used for top-level tab content: None, Slide,
Fade or Rotate, gated by Theme -> Animations. Tabs and footer stay fixed and
existing reset-on-leave navigation remains unchanged. See [theme settings](theme-settings.md).

## Persistent location

Every section uses a location line above the controller hints. It identifies the
active section and current list or menu even when empty, loading or unavailable.
For example, Activity's root shows `ACTIVITY`; its recent collection shows
`ACTIVITY > LAST PLAYED`. Systems include the opened system name; X-TRA includes
Free Games or Demo Scene. Dialogs add their current page title. This location line
uses reserved footer space rather than covering list rows, and updates on return.
