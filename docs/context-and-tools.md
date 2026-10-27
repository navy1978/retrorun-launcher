# Context, details and Tools follow-up

The maintainer accepted this combined increment on 2026-10-20, including the
previous first-scan optimization. This page records changes and their limits.

| Fix | Cause | Implementation and checks |
| --- | --- | --- |
| Credits ignores UI Audio | Music ownership depended only on the Credits page | `Application::syncCreditsMusic` also uses the existing `settings_.uiSounds`; settings changes synchronize immediately. A Linux test runs the actual GUI with initial OFF/ON, changes the real Settings toggle, re-enters/exits Credits and checks decoder ownership. Game audio is unchanged. |
| Gap below artwork | Metadata used the maximum image container height | `GameListView` uses the fitted rectangle returned by the existing `FramedImage`, including its missing-image fallback. No new texture or filesystem work per frame. Portrait/landscape/square/missing/corrupt images, switching and cache tests pass; full-width descriptions clear the game rows. |
| System Info text colors | Labels and values were rasterized together with a fixed RGB | `InfoMenu` separates label/value columns, uses semantic `ThemeColors`, and invalidates cached body textures when its palette changes. `CenteredText` includes color in its cache key. Tests replace the palette while Info remains open, check distinct colors and restore it. The current native theme is still the only selectable theme; an XML theme engine/color-picker is not implemented. |

Related files: `src/app/Application.cpp`, `src/ui/GameListView.cpp`,
`src/ui/InfoMenu.{h,cpp}`, `src/ui/ThemeColors.h`, `src/ui/TextRenderer.h`.

## Controls and focus

Hold Up/Down to navigate lists, L1/R1 to switch main tabs. The existing SDL input
queue/handlers remain the only input route. Navigation repeats after 350 ms,
then approximately every 110 ms; action buttons never auto-confirm or launch.
Logs additionally support L2/R2 and Page Up/Down, one viewport per step with
overlap and chunk-boundary loading. Held triggers repeat after 350 ms / 120 ms.
Release, opposing controls, Back, sleep and wake guards stop repeating.

START/SELECT cannot open another overlay from an existing context. B leaves the
context first. SELECT toggles its own Quick Info root and START its own Quick
Menu root. Credits and Quick Info cross-shortcuts are exercised through the
real GUI by the Linux-only test injector, which is never installed in the OS.

## Game details and Activity

Show metadata includes the actual nested game-folder path and total regular-file
bytes, including disc tracks. It never totals the system's whole ROM root.
Computation happens only on entry: no child symlinks, depth 8, 4096 entries and
a 250 ms soft work budget. Incomplete totals are explicitly marked partial.
Individual filesystem calls may take longer than the soft budget on slow media.

Last Played shows the stored last-launch date/time and launch count instead of
developer/year/genre/description. It reuses `GameListView` and the original
metadata remains available through Show metadata. Date/time preferences apply.
Elapsed play duration is not tracked or displayed yet.

## Scripts and File Manager

Tools now includes Scripts and File Manager, with outlined Changa One Italic
wordmarks converted to PNG offline. Source/hash/license notices are retained.

Scripts offers confirmed macOS metadata cleanup within configured ROM roots
(including their common game-storage parent when applicable). It verifies
AppleDouble or DS_Store signatures, removes regular files only, excludes links
and preserves unrelated `._` files. Work is cancellable and incremental, up to
64 entries / about 5 ms per update, 100000 entries total and depth 32; errors,
skipped files and incomplete work are reported. No shell, EmulationStation,
background daemon or automatic cleanup is required. Tests use disposable files;
automated cleanup tests use disposable files only.

The native File Manager now uses a full-screen utility view and OS requests for
regular-file copy/move/delete, file batches, rename, folder/empty-text creation,
folder totals and bounded PNG/JPEG/BMP/text viewers. Recursive directory deletion
requires confirmation. Text editing and recursive folder copy/move remain deferred. See [tranche3 scope and QA](tranche-3.md). 351Files
builds for comparison; no measured performance advantage is claimed.

Implementation: `src/app/ApplicationTools.cpp`, `src/platform/StorageTools.*`,
the existing `OptionsMenu` row/confirmation renderer and `ShellView` logo rows.
No extra renderer or independent controller handler was introduced.

## RetroAchievements boundary

Activity contains the existing Art Book Water RetroAchievements graphic;
configuration is placed under Tools -> Settings. These are explicit informational
landing pages for now. The pinned RetroRun runtime already owns rcheevos and
token authentication, but does not expose a persistent launcher progress feed.
Account setup, progress synchronization and achievements browsing remain pending.
No second achievements runtime, network startup request or credential storage
was added to the launcher.

## Verification

Linux full suite: 40/40 passed; RG351MP SDK build passed. Final affected tests
also pass after the last audio-ownership/repeat guard adjustment. Tests cover
the real GUI audio/modal flow, log paging/repeat, storage isolation/cancellation,
folder totals, color-cache invalidation and the existing launch/cache lifecycle.

Typical Linux build/test commands (with SDL2, SDL2_image, SDL2_ttf, pugixml,
libxmp-lite and existing scraper dependencies available):

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release -DBUILD_TESTING=ON -DRETRORUN_BUILD_MODULE_AUDIO=ON
cmake --build build -j4
(cd build && ctest --output-on-failure)
```

Physical checks: held Up/Down and L1/R1; Logs L2/R2 hold/release; Credits with
UI Audio OFF/ON; modal START/SELECT; artwork/metadata spacing; nested disc-folder
details; Last Played fields; read-only file browsing; normal game quit/return.
Cleanup remains an explicit confirmed action. No full image rebuild or SD flash
was performed as part of these changes.

### Selecting files and editing names

In File Manager, **Y** toggles selection of individual files. The folder title
shows the selected count; **X → Select / Deselect**, **Select all files** and
**Deselect all** also expose these controls. **X → Copy / Move** applies to the
selected files. Navigate to the destination, then choose **X → Paste here**;
replacement requires confirmation. Folder copy/move remains unsupported.

In the non-password text editor, **L1/R1** move the insertion cursor, **A** types
at that position and **X** deletes the preceding character. The D-pad navigates
the on-screen keyboard. A stationary text viewport follows the cursor through
long names without changing the font size. Physical keyboards also support
Home, End and forward Delete. Password R1 keeps its existing show/hide action.

Leaving the File Manager from the GAMES root requires confirmation. Cancel
returns to the same folder and selected row; navigating to a parent folder
inside GAMES does not ask to exit.

### Network diagnostics

Tools → Diagnostics → Network / Internet is a read-only report: Wi-Fi status,
connected network, signal, local IP, public IP and Internet verification. Wi-Fi
configuration stays under Settings. Reopen the report to run the checks again.
The on-demand system-service worker reads ConnMan and local interface data, then
makes one bounded HTTPS request to the documented [ipify endpoint](https://www.ipify.org/)
for the public IP (IPv4/IPv6). It uses no account, retains no IP log, and never
changes power, scanning, connection or saved network settings. An unavailable
public-IP service is shown as Unavailable, not proof that Internet is offline.
No network work runs in the render loop; B cancels the worker and returns to
Diagnostics.

### Activity removal actions

In Activity → Screenshots, **X → Options** can delete the current screenshot or
all screenshots in the configured gallery roots, after confirmation. The OS
worker removes PNGs and their `.identity` companions only; it does not traverse
subfolders or follow image/sidecar symlinks. Delete all processes the complete
folders, not only the gallery's bounded 512-entry view.

In Activity → Last Played, **X → Options** provides Game options, Remove from
Last Played and Clear Last Played. Removal requires confirmation and changes
only the recent-history file through the library worker's atomic writer. It
never deletes ROMs, SRAM, save states or screenshots.

### Runtime backend and Flycast defaults

Advanced options → Runtime backend uses existing per-system/per-game profiles.
The OS ships `retrorun-go2` and `retrorun-sdl2`; `retrorun` points to GO2. Factory
`retrorun_runtime_backend = go2` is inherited unless a system/game selects SDL2.
Missing settings preserve an independently configured executable. Factory
`retrorun_flycast_game_profile = best_performance` selects the performance catalog;
existing explicit system/game profile overrides retain their normal priority.
