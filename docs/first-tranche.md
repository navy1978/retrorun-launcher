# First-tranche validation

This candidate widens shared action/settings/information dialogs without changing
font size, footer controls, red focus or gold applied-state semantics. At 640x480,
the panel uses 608 pixels including padding, with 16-pixel outer margins. Smaller
screens show fewer rows; firmware confirmation buttons stay above the footer.

## Information

About -> Info receives structured snapshots, never queries the operating system
from rendering. Device/version fields are cached. RAM and relevant mounted storage
are sampled on opening and at most every five seconds while visible. Closed
screens and display sleep do not poll capacities. Game metadata receives file/
folder facts prepared by the application/backend before opening the view.

RAM usage is total minus MemAvailable on Linux; older kernels fall back to
free + buffers + cached + reclaimable minus shared memory, bounded by total.
macOS development uses native memory statistics. Storage usage is total minus
free blocks; available is the space available to an ordinary writer. Reserved
filesystem blocks can therefore make used + available smaller than total.
The dark/gold occupancy bars show used/total, not battery or critical state.
Read-only partitions are identified; virtual filesystems and duplicate Linux
bind mounts are omitted. Unknown capacities are not invented.

## Backend ownership

The core backend's `prepare` operation returns a state choice or a launch vector,
working directory and optional firmware warning. Existing per-key profile merging,
slot identity and BIOS requirements are reused. The UI does not construct the
normal RetroRun launch command. Supervisor/activity preparation, shared runtime
configuration discovery and safe storage-root discovery are SDL-free modules.
See [remaining boundaries](component-boundaries.md); this is not a claim that all
legacy fallback/library/settings persistence has become autonomous IPC.

Internet is under Tools -> Settings. Leaving it returns to that row; reopening
performs an explicit status request. No automatic scan is added.

## Maintainer check on RG351MP

1. Open Settings and several selectors/confirmation dialogs. Ordinary titles
   should fit; genuinely long text scrolls at the existing readable font size.
2. Open Activity -> RetroAchievements and trophy details. Verify title, badge,
   description and long-text scrolling, then B without losing context.
3. Tools -> About -> Info: scroll down through RAM and each partition. Check
   used/total, available, read-only labels and gold occupancy bars. Close/reopen.
4. Tools -> Settings -> Internet: status, explicit scan and B. B must restore
   Internet; A should reopen it. Existing credentials should remain remembered.
5. Launch a game with no saved slots; exit. Launch one with saved slots and test
   an explicit slot and Start new game. Confirm normal return and state preservation.
6. Check Advanced options inheritance and a firmware warning where a verified
   required BIOS is missing; Cancel and Launch anyway must retain their meanings.
7. Diagnostics: Left/Right/Stereo, rapid repeats and B during a tone. Check channel
   identity/level using the actual speakers; boot once to listen for a startup pop.

Automated dummy SDL and synthetic core/state fixtures cannot certify physical
speaker wiring, acoustic transients, battery life or complete SD first-boot behavior.

## Candidate checks

Linux full suite: 66/66 passed. The additional checks cover capacity parsing,
mount aliases/virtual filesystems, static marquee continuity across capacity
refresh, wide dialogs, Settings/network Back/reopen, and autonomous launch/state/
firmware replies. Existing audio, controller-exit, navigation, account and saved-
slot GUI integration tests pass. ARM GUI and standalone core helper build pass.
Native 640x480 capacity/settings/achievement previews were inspected.

Read-only RG351MP queries return RAM and four distinct mounted filesystems with
correct read-only flags. Mixer channels have equal digital gain; route is HP.
This does not establish the actual physical jack connection or speaker mapping.
The ARM backend successfully prepared a synthetic state choice and explicit slot
launch without executing an emulator or using user game/save data. Diagnostic
fixtures were removed. GUI/backend/catalog installed into the existing reversible
candidate; checksum checks pass, shared runtime configuration unchanged, zero
launcher restarts. Physical acceptance remains the checklist above.

## Visual feedback follow-up

The maintainer accepted the initial popup, Internet, launch and Advanced options
checks and reports the pop is gone. Info now distinguishes MEMORY and STORAGE
with explicit headings/rules. A shared narrow scrollbar appears when a list or
text viewport overflows, including Info, metadata, menus/timezones, Systems,
screenshots, log chunks and automatic descriptions/credits. Log continuation
sentinels indicate older/newer chunks without claiming a full journal size.

Confirm buttons remain equal but are sized from the larger translated label
(including custom action names), not half the panel width. Measurements are
cached until labels/font change. Restart uses a bounded circular-arrow outline.
The follow-up needs only visual confirmation of these changes; previous accepted
network/launch/settings behavior is retained.
