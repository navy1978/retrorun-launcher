# Theme settings and display sleep

Tools → Settings contains Theme, Language and Screensaver. START retains
confirmed restart/shutdown and current-system scraping; SELECT stays read-only.

Theme offers Animations ON/OFF, Metadata ON/OFF and system transitions None,
Slide or Fade. The selected transition also applies to left/right system changes
inside game lists, retaining each system's selection. Tab/footer chrome stays
fixed. Game-page effects use two temporary GPU snapshots (about 2.34 MiB at
640×480), released at completion (280 ms) or interruption. There is no pixel
readback or worker. Unsupported render-target/allocation failures fall back to
immediate navigation. Total transition cost still needs hardware measurement.
Animations OFF disables motion; None skips the switching effect
while allowing floating if animations are enabled. Tabs remain instantaneous.
Metadata OFF hides artwork, developer/year/genre and description, and centers
the existing list width. Selection and loaded game data survive mode changes.
Preferences are atomically saved in launcher.xml; no per-frame file reads.

Screensaver choices are Off, 1, 3 or 5 minutes (default 3). The launcher draws
one black frame and requests backlight power-off through the portable backend
when supported. It retains data in RAM and waits for events with a one-second
maximum timeout for existing IPC; no rendering or status polling runs asleep.
The first wake input is consumed, with a short release guard. Scraping and
power actions postpone sleep. A running game owns its own display lifecycle.
On platforms without backlight control only the launcher view is blanked.
Hardware power/battery savings have not yet been benchmarked.

Action feedback uses one cached, noninteractive toast for favorite changes,
settings persistence and scraper outcomes. It expires after 2.2 seconds,
coalesces repeated actions and adds no thread or notification service.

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
