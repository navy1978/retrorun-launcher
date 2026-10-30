# Launcher translations

English is the default and the fallback for missing messages. Italian remains
available. Spanish (`es`), French (`fr`), Dutch (`nl`), German (`de`) and Portuguese
(`pt`) have initial menu catalogs, selectable in Settings → Language.

The new catalogs currently contain 304 entries each, covering primary
navigation, common actions, several settings and the remote-backup workflow.
Of the existing 777 Italian message IDs, 167 are covered by each new
catalog. Coverage is therefore partial: technical dialogs, long explanations and
some backend errors still appear in English. Native-speaker review and complete
message coverage are release tasks, not claimed complete here.

The existing GNU MO loader, UTF-8 fonts, cached text renderer and persisted
language setting are reused. Catalogs load only at startup/language change;
there is no online translation service or per-frame file access. Original game
metadata and upstream credits remain unchanged.

Edit `po/<language>.po` and run `msgfmt --check` (the regular CMake build does this
for every catalog). `messages`, `launcher-settings`, `options-menu` and
`navigation` validate default/fallback behavior, catalog loading, independent
focus/applied state and refresh of cached labels.
