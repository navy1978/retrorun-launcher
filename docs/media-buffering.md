# Network playback buffering

`AdaptiveBuffer` controls mpv's existing compressed-packet cache through IPC.
It does not proxy the stream, create another cache or change decoder settings.
Network streams start with a two-second resume threshold and ten seconds of
read-ahead. Actual underruns raise the resume threshold to 4, 8 and at most 12
seconds; read-ahead remains bounded to 30 seconds. Packet memory starts at 96 MiB forward and 4 MiB backward; adaptive
read-ahead updates the forward bound between 64 and 120 MiB; these are not total process-memory limits.

The controller consumes `cache-speed` (bytes/s), audio/video bitrates (bits/s),
cache duration and playback state. At most once per second it smooths the delivery
to consumption ratio. Three seconds of low reserve, or falling reserve below six
seconds with inadequate delivery, enables twenty-second read-ahead. Low delivery
alone is insufficient: full caches throttle reads, and live servers may only
produce data at playback speed. This policy never initiates a pause. mpv decides
when its queues have actually run out. Commands are sent only on target changes.
Missing, stale and invalid telemetry cannot establish a throughput deficit.

After 45 seconds with fresh, healthy reserve, recovery targets decrease slowly.
Seeking, user pause, initial buffering and clock jumps must not count as network
underruns. An observed position jump larger than two seconds inhibits adaptation
for eight seconds; this is a conservative guard, not timestamp repair. A cache
pause with a fresh reserve of at least two seconds does not raise the recovery
threshold. Session changes reset all measurements and targets.

Timestamp holes can make duration-based reserve misleading. The controller does
not rewrite packet PTS/DTS or recover missing compressed pictures. Such streams
require separate demux/clock investigation; increasing memory or wait time is not
a proven remedy. Cached-file replay and matching online playback should be
compared before attributing the fault to networking or hardware decoding.

Tests: `adaptive-buffer`, `media-player`, `media-overlay`. On hardware compare a
stable live channel, a bursty channel, VOD, seeking and rapid channel changes;
record cache pauses, A/V synchronization, decoder mode and memory. No improvement
on a particular stream is established by unit tests alone.

The player layout crosses the launcher/frontend-backend shared-library boundary.
Deploy the executable and matching backend together. ABI version 6 prevents a new
launcher from silently loading the older version-5 player layout.
