# Optional tracker module decoder

RetroRun OS pins libxmp-lite 4.7.4 from the official libxmp release, SHA256
`d4b6108b6e8c7ecc106403bc4bab28fb46686867a7b5247567371ad557634c12`.
Its MIT-licensed compact player supports MOD, XM, S3M and IT.
Source: https://github.com/libxmp/libxmp/releases/tag/libxmp-4.7.4

Enable `-DRETRORUN_BUILD_MODULE_AUDIO=ON` with libxmp-lite installed. This builds
`retrorun-module-probe PATH`, an explicit PCM decoder diagnostic, not a music
player. It validates a bounded input, decodes a fixed buffer and exits without
opening audio. The GUI does not link libxmp-lite at startup. Credits dynamically loads it to
play the supplied theme music/menu.mod through SDL audio, then releases the
decoder/audio device on exit, sleep or game handoff. A changes only credit-scroll
speed. PCM UI cues mix into the music device when UI sounds are enabled.
No general music browser is added. Normal UI effects use cached SDL WAV only.

The RG351MP MinSizeRel shared library measured 155184 bytes before stripping
and depends only on existing libc/libm. These are file-size measurements, not
CPU/RAM playback benchmarks. A synthetic original Protracker module produces
nonzero PCM; invalid and missing modules are rejected. Other formats still need
representative playback coverage before claiming hardware compatibility.

The upstream 4.7.4 CMake package config misspells CMAKE_CURRENT_LIST_DIR; the
optional target resolves the installed header/library directly without changing
upstream source. Normal builds with the option OFF need no module library.
