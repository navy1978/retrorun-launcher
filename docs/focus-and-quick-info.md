# Focus, applied state and Quick Info

The native palette in `src/ui/ThemeColors.h` distinguishes navigation focus
(`focus`, existing red), applied state (`active`, existing Favorites gold
**#FFCD40**), primary text (`text`) and secondary/disabled text (`label`,
`disabled`). `panel`, `row` and `separator` provide the existing dark palette.
New palette members have defaults; older callers can retain their original
text/label/heading overrides. OptionsMenu and InfoMenu accept palette updates.
This does not introduce a theme loader or a selectable theme catalogue.

`MenuItemVisual.h` draws focus and applied state independently. A focused row
keeps its red background even when it also has a gold check. The check uses
SDL lines, avoiding font coverage problems, textures and allocations.
Disabled visual state suppresses focus and uses a grey indicator. Current
menus generally hide unsupported controls instead of offering disabled rows.

Applied indicators are used in Language, Transitions, Screensaver timeout and
timezone city selection. Theme/UI toggles show their configured ON/OFF value
with a small gold check. Existing setting summaries (language, transitions,
Flat/Case, sleep timeout and date/time) use gold values. Ordinary navigation,
actions and brightness do not acquire misleading applied checks.

Language receives the actual `settings_.language` when opened. Navigation only
changes its cursor. Application selects the catalogue and saves the candidate
configuration before accepting it; failure restores the previous catalogue.
The existing close-on-success behavior is preserved. Reopening uses the saved
language, not the previous cursor position. Transitions and sleep timeout now
keep pending requests separate from applied values; their setters acknowledge
successful configuration saves. Timezone already had this distinction.

Favorites retain their existing gold star, using the same palette constant.
Systems, console illustrations, tabs and footer are unchanged. Core choice,
network connection selection, theme selection and achievement status have not
been invented or implemented by this change.

Quick Info uses one subtle panel, thin separators, gold cached icons, muted
labels and white right-aligned values. It retains the existing four fields,
button handling and open-only five-second polling. A compact battery outline
and primitive fill accompany the existing percentage and charging text. The
fill is gold normally and red at <=5% while not charging. Zero has no fill;
unknown battery information has no bar and retains the unavailable label.
The current backend represents absent and unreadable batteries identically.
No new monitoring service, per-frame polling or shell command was added.

## Verification

Linux native build and full CTest suite: 41/41 passed. Extended menu tests cover
independent language focus/applied state, unacknowledged requests, reopening,
custom palette, transition acknowledgement and disabled visual state. Existing
settings tests cover persisted language and failed-save protection; Favorites
and Systems tests preserve their existing rendering. The real application
SDL event test covers modal shortcut isolation and UI audio.

Quick Info uses an injectable status provider for deterministic UI tests;
production continues calling the same native service. Tests cover 100/50/20/
10/5/0 percent, unknown battery, charging, valid/long/unavailable IP, palette
changes, read-only behavior, sampling throttle and no polling while closed or
rendering. SDL screenshots were inspected at 640x480; resize rendering was also
checked at 320x240 and 1280x720. Mock battery states are test data only.
RG351MP cross-build succeeds. Physical visual acceptance remains with the
maintainer; no claim is made about physically draining the battery for tests.

Build using the existing configured Linux native build directory:

```sh
cmake --build <native-build-directory> -j4
cd <native-build-directory>
ctest --output-on-failure
```

The existing RG351MP SDK build uses:

```sh
cmake --build <rg351mp-sdk-build-directory> -j4
```

On the console, open Tools -> Settings -> Language, move away from the applied
language, then apply another and reopen. Check the gold mark and red focus
independently. Repeat for Theme -> Transitions or Display -> Screensaver.
SELECT opens the redesigned read-only information panel; B closes it.
No commit, push or complete OS image rebuild is part of this change.
