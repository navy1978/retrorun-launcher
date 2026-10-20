# Theme settings and display sleep

Tools → Settings contains Theme, Language, Display, UI sounds, Notification vibration and Date & Time. START retains
confirmed restart/shutdown and current-system scraping; SELECT stays read-only.

Theme offers Animations ON/OFF, Metadata ON/OFF and system transitions None,
Slide or Fade, plus Game Cover Style Flat/Case (default Flat). Case is a responsive
nine-patch around the final fitted cover, including missing artwork. Metadata
follows its bottom; the setting persists without a library scan. See
[the visual trial](cover-case-and-systems.md). The selected transition applies to left/right system changes
inside game lists, retaining each system's selection. Systems and Activity collection
selectors now use static vertical logo rows, independent of the animation setting. Tab/footer chrome stays
fixed. Game-page effects use two temporary GPU snapshots (about 2.34 MiB at
640×480), released at completion (280 ms) or interruption. There is no pixel
readback or worker. Unsupported render-target/allocation failures fall back to
immediate navigation. Total transition cost still needs hardware measurement.
Animations OFF disables motion; None skips the switching effect
while allowing floating if animations are enabled. Tabs remain instantaneous.
Metadata OFF hides artwork, developer/year/genre and description, and centers
the existing list width. Selection and loaded game data survive mode changes.
Preferences are atomically saved in launcher.xml; no per-frame file reads.

Display groups Brightness (when supported) and Screensaver. Left/right adjusts
brightness by approximately five percentage points, with a 5% minimum in the UI.
The native backend reads the current driver value on menu entry/action, so
hardware-key changes survive launcher/game return. RetroRun OS stores a small
percentage file for its existing hardware helper to restore at service startup.
The helper captures the current value at clean stop, including physical-key
changes, and skips rewriting an unchanged value. No new service is introduced.

Screensaver choices are Off, 1, 3 or 5 minutes (default 3). The launcher draws
one black frame and requests backlight power-off through the portable backend
when supported. It retains data in RAM and polls the existing SDL input queue
at 50 ms intervals while asleep, yielding between checks. This avoids SDL2
KMSDRM's internal 1 ms wait fallback. Existing volume IPC is serviced on the
same loop; no rendering or status polling runs asleep.
The first wake input is consumed, with a short release guard. Scraping and
power actions postpone sleep. A running game owns its own display lifecycle.
On platforms without backlight control only the launcher view is blanked.
Hardware power/battery savings have not yet been benchmarked.

Action feedback uses one cached, noninteractive toast for favorite changes,
settings persistence and scraper outcomes. It expires after 2.2 seconds,
coalesces repeated actions and adds no thread or notification service.
Notifications sit at bottom right, just above the button hints, with the same
thin red border as the volume display. Volume sits at bottom left on the
same baseline. Separate bounded lanes avoid overlap at small resolutions.
Both share a 180 ms slide at each end of their lifetime (toast 2.2 s, volume
1.8 s); only these brief phases animate. Repeated updates extend visibility
without restarting a settled panel. Theme Animations OFF disables both slides.

## Console check

1. Tools → Settings → Theme: toggle Metadata, verify centered list and unchanged
   selection, then restore Metadata and check cover/data return.
2. Enable Animations, try None/Slide/Fade while switching systems. Disable
   Animations and confirm immediate switching. Check the same effects with
   left/right from a game list, including wraparound and Metadata OFF. Move up/down
   or open a menu during an effect: it must stop cleanly. Return to each system
   and verify its previously selected game. Tabs always switch immediately.
3. Change English/Italian under Settings → Language; verify both menus.
4. Add/remove a favorite through X and check the brief notification and star.
5. Choose Screensaver → 1 minute. Wait idle, press a button: the display should
   return without executing that button's normal action. Try volume wake too.
6. Launch/quit a game and verify the originating section, selection and settings.

Linux tests: cmake --build <build-dir> -j4, then run ctest --output-on-failure
from that build directory. RG351MP SDK uses the existing cross toolchain.
The first SDL_ttf test fixture uses prose because older SDL_ttf wraps only at
word boundaries; giant unbroken words do not test normal description scrolling.


## UI sound effects and notification vibration

Tools → Settings → UI sounds toggles the cached theme WAV effects (default
OFF). Navigation uses Tunetank Navigation Select Tick; accept/back/menu/context
buttons use Button Beep Tap. Navigation Menu Select plays once after the first
usable frame when UI sounds are enabled. Attribution is in Credits and sounds/README.md.
No audio device is opened while OFF. When ON, playback replaces the previous
short cue instead of queuing a backlog; the device pauses when drained. Display
sleep and game handoff close the device; cached PCM survives an in-process
suspend/resume. No SDL_mixer or module decoder is needed for UI WAV effects.

All action toasts and volume notifications request a 90 ms SDL controller rumble
pulse when supported. Bursts within 150 ms coalesce. This backend borrows the
existing controller and stops feedback before closing it; no second input scan,
per-frame rumble poll or OS daemon is introduced. Tools → Settings → Notification vibration toggles all pulses (default ON),
including volume, and stops an active pulse when disabled. Vibration is
independent of UI sounds and visual animations. Battery threshold warnings remain pending.

Credits plays the theme track `menu.mod`, provided by the maintainer from
https://modarchive.org/. Music stops when Credits closes or the display sleeps;
it is independent of the UI-effects toggle. Decode state is released on exit.
