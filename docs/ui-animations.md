# Launcher animations

Tools → Settings → Theme → Animations persists `animationLevel` in the existing launcher settings: `full` (default), `reduced`, or `off`. Older explicit configurations disabling both animation switches migrate to Off. Existing theme and artwork controls remain available.

Full adds a 110 ms ease-out row highlight, a 600 ms clipped light sweep after 1500 ms idle (at most once per 4 seconds), a 170 ms cover crossfade with 97–100% zoom, 140 ms metadata fade and a 300 ms translucent white sweep on the selected Systems/Tools arrow. Reduced keeps selection movement and fades, without sweep or zoom. Off makes changes immediate. Rapid navigation replaces or skips transitions; it never queues them. Focus loss, hidden views and game launching cancel decorative motion.

`SelectionMotion` uses wrap-safe elapsed monotonic SDL ticks. `CoverPresentation` owns two reusable render targets, bounded to 512 pixels on their longest side. `GameListTransition` reuses the existing page snapshots. Render-state guards restore target, scale, viewport, clip and blend state. Theme geometry, case layout and reflection behavior are preserved.

Artwork decoding, reference-shape discovery and cache reads run through the existing VintageCover worker. UI texture creation occurs only when accepting a current result, outside animation drawing. Original covers take priority. A 4 MiB/32-entry texture LRU per game-list view retains hot covers; shared ownership pins active textures safely during eviction. The existing worker CPU cache remains separately bounded at 8 MiB, with one replaceable pending request. Cover snapshot targets are additional bounded storage. Stable animation drawing performs no artwork file reads or repeated texture uploads.

Idle motion uses existing event deadlines instead of sleeping in input processing. Redraws are bounded by the frame deadline and interruptible SDL event waits. There are no new dependencies or threads.

## Validation

Native Linux tests cover timing, wraparound, rapid cancellation, modes, texture ownership/eviction, bounded snapshots, render-state restoration, settings, game-list layout, transition behavior and asynchronous artwork replacement. An actual SDL application test covers cached-cover upload counters, mid/end snapshots, rapid input, focus pause and persistence of all modes. macOS launcher and ARM GO2-device-target launcher builds succeed; the macOS system-service target is disabled because its required libarchive version is not locally available.

Set `RETRORUN_UI_PROFILE=1` to enable fixed-storage aggregate timing reports every five active seconds and at shutdown. Reports separate update, draw and present time, plus work average/p95. This is rendered-frame work, not idle FPS or emulation performance. Profiling is disabled by default.

Linux VM SDL software-renderer fixture measurements: first 101 rendered frames averaged 4.032 ms work, p95 5.790 ms; subsequent 42 frames averaged 5.624 ms, p95 10.493 ms. These are not RK3326 measurements or an A/B speedup claim.

Pending physical RG351MP checks: sustained D-pad scrolling, L/R system navigation, Favorites/Activity, real theme changes, missing/original artwork, Flat/Case, launch/return and focus lifecycle. Measure cold/warm navigation, process memory and frame timing on the actual KMS renderer before claiming sustained 60 FPS. The candidate was installed on the RG351MP at the user’s request on 7 November 2026; startup and matching ABI 3 were verified. Interactive visual and performance checks remain pending.

The frontend backend ABI is now 3 because persisted settings change a shared C++ layout. Deploy the launcher together with its matching `libretrorun-frontend-backend.so.3`; do not reuse ABI 1 or 2. Build-time lookup rejects older libraries.

The accepted Systems navigation stays stationary. Tools uses the same 300 ms white sweep; selecting a tool restarts only that bounded effect. Physical MP testing accepted the animation and revised vintage layout; the Tools addition still needs the user’s visual confirmation.

The idle white selection sweep is shared by menu rows, settings/core options, confirmation buttons, screenshot lists and keyboard selection cells, as well as game rows and Systems/Tools arrows. A single menu idle clock resets on input, uses the existing TextMotion deadlines, and draws twelve translucent bands only during its 600 ms active window. Reduced/Off suppress it. No offscreen surfaces or per-frame allocations are added; renderer clip, blend and color are restored. Systems/Tools retain the accepted 300 ms immediate pulse in addition to the idle effect.
