# RetroRun FE notification layout review

Status: analysis/proposal, not an implemented FE change. Source inspected at
RetroRun `3df7cbee19899aa5836f19e7e5e4d8e09ee127ed`; unrelated local video
experiments were left untouched.

## Existing behavior and concrete problems

- `src/video/ui-renderer.cpp:uiRenderOverlays` independently enables FPS (top
  right), screenshot (bottom right), state operations (bottom center), pause/exit
  (bottom left), and core/fast-forward/achievement messages (top left).
- `src/go2/display.cpp:blit_surface_status` scales/anchors each surface without
  testing other surfaces' rectangles. SDL has corresponding independent slots
  in `src/platform/platform_sdl.cpp`. Long bottom-center and bottom-corner panels
  can occupy the same pixels. This follows from the source; no new hardware
  overlap reproduction or decoder/performance measurement was performed.
- `PopupMessage::width` uses text byte count without a display-width limit or
  wrapping. Merely moving these panels to another corner will not fix that.
- Top-left arbitration silently favors achievements over core messages over
  fast-forward. Only achievements have their own deduplicating queue, rather
  than all notifications participating in one policy.
- The bottom-left popup is redrawn on visibility changes, rather than message
  changes. Switching between exit/pause while still visible can retain old text.

## Recommended presentation

Use two coordinated roles instead of five competing message locations:

1. A compact persistent status strip: FPS if enabled, pause/fast-forward only
   while active, exit-hold progress only while held. Treat these as state, not
   repeatedly queued events. Keep it out of the transient notification area.
2. One bottom-centered transient card, visible only when useful. Examples:
   screenshot saved, slot saved/loaded, core information, achievement, failure.
   One card at a time, icon and short text, optional second line/progress. On
   640x480, start around 420px wide, capped at viewport width minus 16px, with
   height determined by one/two lines and existing readable font metrics.

Preserve the current theme colors and fonts, a dark opaque background, modest
accent and clear text. Keep the position predictable; do not scatter messages or
move them between corners depending on which one is free. Size in final display
coordinates, respecting safe margins, rotation and aspect/viewport constraints.
Do not stretch the game's image or change its aspect ratio to make room.

## Event policy

- Central bounded scheduler (initial capacity eight), monotonic deadlines,
  priority, duplicate/coalescing key and short expiration for stale information.
- Errors and active save/load progress outrank success/info. A completed save
  replaces its progress card instead of becoming another queued panel. Repeated
  volume/slot changes update one entry to their newest value.
- Achievements use the same card scheduler, preserving badge/title and their
  existing four-second presentation. No second independent achievement queue.
- Pause is a persistent badge; it cannot hide an error or consume queue slots.
  Exit confirmation is immediate, not delayed behind screenshot messages.
- Menus/loading own their existing full overlay. Suppress gameplay cards there;
  expire stale incidental messages rather than showing a burst on menu close.
- Bound UTF-8 text by rendered font width; at most two lines, then ellipsis.
  Log full technical detail through existing logging, not a permanent HUD panel.

## Lightweight integration and verification

Reuse `PopupMessage`, current icon/theme primitives, RGB565 surfaces and the
existing compositor. Initially map one transient surface to `bottom_center` and
one coordinated persistent surface to `top_right`; disable the superseded corner
message slots. No new dependency, renderer, fullscreen copy or permanent worker.
Render/cache surfaces only when content or progress changes, with explicit
ownership and a bounded queue. Sources publish events; only the presentation
thread mutates surfaces. Keep existing input, SRAM and core callbacks intact.

Test simultaneous screenshot/save/pause/achievement/error; repeated slot changes;
long UTF-8 text; menu entry/exit and pause; expiration/preemption; software/GL,
GO2/SDL, noninteger scaling and rotation. Verify no intersecting rectangles,
stale cached text, unbounded events or steady-state allocations. Measure the real
RG351MP path before adding any optional fades. The first implementation should
prioritize readable, stable presentation over decorative animation.
