# Core option navigation

Core options are grouped for every core. The existing N64 active graphics-plugin
filter remains unchanged: inactive plugin options are hidden. Other cores use
categories recorded by the Libretro v2 metadata probe when present. Existing v1
catalogs remain compatible; key/label matching conservatively groups audio,
controllers, video and performance settings. Unclassified options remain in
General. No option is dropped by this fallback classification.

Metadata probes can capture v2 categories with RETRORUN_PROBE_OPTIONS_V2=1.
There is no core initialization or probing during menu rendering. Saved values,
inheritance and per-game/system scope are unchanged. Back restores the option
selection, including within categories.

Opening an inherited RetroRun/input/core setting displays its effective value
beside the Auto (system/global) choice, including when an explicit override is
currently selected. This is the configuration value
resolved by the backend, not a guess at a core's runtime decisions. Values such
as Auto (core) remain automatic when they require loaded content to resolve.

## System launch defaults

A system's `<retrorun><defaults>` may contain ordinary validated `<setting>`
elements, for example `<setting key="retrorun_tate_mode" value="enabled"/>`.
These override the base file only; explicit global/core/system/game preferences
still win. They are materialized in the existing temporary runtime profile and
participate in inherited-choice display. They never modify global configuration.
The Arcade TATE and FBNeo TATE OS definitions use this mechanism. Archives and
parent/BIOS dependencies remain under the core's native loading policy.
