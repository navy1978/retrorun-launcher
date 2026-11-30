# Settings and theme previews

Settings has four categories. Existing actions and saved preferences remain
available; returning from a subdialog restores its category and selection.

| Category | Entries |
| --- | --- |
| Appearance | Interface, Font size, Language, Display, Theme, Theme track |
| Library | RetroAchievements, Core Manager, Manuals, BIOS source |
| System | Date & Time, Internet connection, Controllers & hotkeys, Notification vibration, RetroRun FE, Power |
| Audio | Audio output/volume, UI sounds, Background music, UI music volume, Music source |

Power contains restart and shutdown. Both retain the confirmation dialog and
select Cancel by default. Quick Menu power actions remain available.

Under Appearance → Theme, moving focus previews the effective
palette on the right, including contrast, selection, text and active colors.
The gold check remains on the applied theme. **A opens an application confirmation; B cancels the preview.**
The confirmation explains that FE changes too. Apply to both saves both choices;
Cancel opens the independent FE chooser. Backing out of that chooser saves neither choice.
Previewing never reloads fonts/assets or changes the running theme. Native
rendering keeps the preview current without storing screenshots for every theme.
The preview and category menus are checked at 640×480 and 480×320; hardware
acceptance is separate from software layout checks.

RG351MP retains R3 + Volume for brightness. RG351P/M uses L3 + L1/R1
(lower/raise); the device daemon owns the adjustment in menus and games. The launcher shows
a sun, percentage and level bar in the same notification lane as volume. Playback
uses the corresponding brightness bar in its video overlay; no decoder or audio
settings change when adjusting the backlight.

Free Games and Demo Scene keep their own headings and empty-state help. If an
initial catalog cannot load, B restores X-TRA and the selected entry. An error on
an already loaded library preserves that library instead of discarding it.

Settings > System > RetroRun FE exposes the independent in-game theme and global
runtime defaults. Global defaults reuse the existing profile validation/store;
core, system and game overrides retain their precedence. No selected game or
installed core is required. These changes apply to subsequent game launches.

Settings > Appearance > Interface > Screen effect offers Off (default), Scanlines
and CRT. This preference affects the launcher independently of game shaders.
CRT uses a cached radial mesh, RGB grille and vignette; scanlines use a cached
modulation texture. Both are applied to completed UI frames without framebuffer
readback or an additional idle redraw loop. On older SDL without geometry the
CRT modulation remains available without curvature.

**Navigation hints** in the same Interface menu removes the entire bottom navigation area when disabled. It is on by default.

P/M's analogue volume wheel exposes no measurable position through the current
input/mixer interfaces. The volume bar reports software mixer changes, not a
fabricated wheel percentage.

P/M motor feedback uses the device daemon's bounded PWM pulses because the USB
controller has no force-feedback interface. The daemon stops each pulse after
at most one second, independently of GUI input or game launch. Controller tests
use a full-screen list so the right stick remains visible at480x320, and list
only the analog/trigger axes supplied by the current controller mapping.
