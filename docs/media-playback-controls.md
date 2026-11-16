# Media playback controls

| Control | Action |
| --- | --- |
| A | Pause / resume |
| B | Close the open information panel; press again to return to the list |
| Y | Cycle Auto, 16:9 and 4:3 aspect ratios |
| X | Show / hide current and next programme details |
| START | Show the compact information bar |
| SELECT | Show / hide the controls (on release) |
| Hold SELECT, press B | Show / hide video statistics |
| Up / Down | Next / previous channel; scroll pages while programme details are open |
| Left / Right | Seek backward / forward 10 seconds |
| L1 / R1 | Seek backward / forward 30 seconds |
| L2 / R2 | Seek backward / forward 5 minutes |
| R3 + physical volume keys (RG351MP) | Existing system brightness shortcut |

In the channel list, **X** opens the selected channel's EPG details. During
playback, **X** opens the same guide information without stopping the video.
The guide shows times, titles and descriptions supplied by the configured
XMLTV source. If no guide is available, the panel says so. Up / Down changes
pages, and B closes the panel without changing channels.

Statistics include source FPS, estimated video-filter FPS, output and decoder
drop counters, A/V sync, buffered seconds, read speed, codec, resolution and
decoder. Estimated video FPS is not a measurement of physical display refresh.
Unavailable properties are shown as unavailable, and stream-specific readings
reset when changing channels.

Brightness uses the existing system service and shortcut; the player only
shows feedback while the modifier is held. Desktop keyboard equivalents are
X for programme details and F3 for statistics.

RetroRun OS advertises its patched mpv capability through `RETRORUN_MPV_TS_RECOVERY=1`. The player then enables MPEG-TS discontinuity recovery only for network sources and resets it for local file replacements. Manual timing/audio calibration for malformed channels is not a playback default.

The network MPEG-TS recovery threshold defaults to five seconds. An optional
`RETRORUN_MPV_TS_THRESHOLD` value in `(0, 60]` overrides it; invalid values use
five. Local files do not inherit this network recovery setting. Channel changes
reuse the player without repeating initial prebuffering; normal cache pausing
still handles underruns. No global audio-delay or `correct-pts` override is added.
