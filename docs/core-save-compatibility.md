# Alternative cores and saved states

The core-manager backend resolves compatibility and storage. SDL only displays
its state list and passes back an opaque state ID and slot. Resuming a state
chooses the installed compatible core with the recorded binary fingerprint,
without changing the saved global/system/game core preference.

## Storage and legacy data

For systems with alternatives, the declared `legacySaveCore` retains the original
saveDirectory. Other stable cores use `saveDirectory/cores/system/<core-file>`;
user cores use `saveDirectory/cores/user/<core-file>`. SRAM and memory cards are
therefore separated between these cores. No automatic cross-core SRAM conversion
or copying is attempted. Systems without alternatives retain their old layout.

The backend lists numbered slots and the independent latest session across all
declared cores, including missing alternatives. Slot IDs are derived from known
paths; callers cannot supply arbitrary state paths. A matching installed binary
is necessary when the sidecar records a core fingerprint. Changed/unavailable
cores, different platforms/ROM identities and wrong recorded lengths are blocked.
Full payload integrity is checked on explicit resume. Old states without enough
evidence remain unverified and require confirmation; no core provenance is
fabricated for them. Disc-descriptor ROM identity remains conservative/unverified.

Explicitly resuming a legacy state created by an alternative copies that chosen
slot and available sidecars into its core directory, preserving the original.
An existing different destination slot is never overwritten. Memory use is
bounded by streaming buffers; a slow legacy migration has a separate IPC timeout.
A killed migration may leave an unrecognized temporary file, never replacing the
original state. A user must still keep backups before emulator/core upgrades.

The creating core name/hash is shown in the state preview and X -> Saved-state
information. X on a state offers Resume and information, rather than game
favorite/scraping actions. Game metadata includes saved-state core labels.

## Shipped choices

Saturn keeps Yaba Sanshiro as default and adds Yabadabadoo. Dreamcast, Naomi and
Atomiswave use **Flycast 2022 LE** by default and also offer Flycast and Flycast
2021. The former Flycast 2021 LE / Flycast 2022 Low-End packages refer to the
same low-end project, not separate selectable cores. Upgrade-only archived
binaries may be declared with `stateOnly="true"`: they remain eligible for exact
saved-state resume but are omitted from the core menu and cannot be selected
as a new preference. This preserves old binary identities without duplicate
normal menu entries. Their original storage ownership must be retained.

Configuration migration adds alternatives, preserves custom choices/paths and
changes only a recognized former factory default. Core option defaults are
imported at build time from the AmberELEC reference only when the exact option
and value are supported by the audited core catalogs. Explicit user values win.
Frontend/device/account/path settings are not imported from that reference.

## Validation / release gate

Synthetic backend tests cover transient original-core resume, preserved legacy
SRAM/states, distinct same-numbered slots, absent/changed cores, forged IDs,
corrupt payloads, scope precedence and idempotent profile upgrades. SDL captures
at 640x480 cover the state chooser, dedicated context, core details and Back.
Target SDK metadata probes verified 87 Flycast, 70 Flycast 2021, 92 Flycast 2022 LE
and 16 Yabadabadoo options without running games. This does not establish
hardware gameplay or performance. Clean-SD and actual handheld acceptance remain
required before a 1.0 release; do not label this candidate as a validated 1.0.
