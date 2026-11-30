# Native themes

Tools → Settings → Appearance → Theme applies a native palette, assets,
font and bounded layout settings without rescanning ROMs or changing navigation.
Theme accents and applied-state checks retain their separate roles. The existing atomic
launcher settings file stores `<nativeTheme>ID</nativeTheme>`; a failed save
leaves the applied theme unchanged.

Bundled themes live in `resources/themes/ID/`, installed under
`/usr/share/retrorun-launcher/themes`. Writable themes live beside `launcher.xml`
in `themes/ID/`; normally `/storage/.config/retrorun-launcher/themes/ID/`.
A writable manifest takes precedence over the same bundled ID. IDs use lowercase
ASCII letters, digits, hyphens and underscores, up to 64 characters.

```xml
<theme version="1" name="My theme">
  <colors background="#121216" text="#EBEBF0" label="#919196"
          focus="#C30019" active="#FFCD40"/>
  <typography font="fonts/main.ttf" heading="24" menu="20"
              secondary="17" footer="14" log="16"/>
  <layout padding="12" rowGap="3" contentInset="0.08333333" rowScale="1"/>
  <assets>
    <asset name="icons/systems/gb.png" path="logos/game-boy.png"/>
  </assets>
  <audio inheritSounds="false">
    <track id="night" label="Night" path="music/night.ogg"/>
  </audio>
</theme>
```

Color tokens: `text`, `label`, `heading`, `focus`, `active`, `disabled`, `panel`,
`row`, `separator`, `background`, `selectedRow`, `overlay`, `track`. Omitted
colors inherit native defaults. Values accept `#RRGGBB` / `#RRGGBBAA`.
Neon Red reproduces the original palette. High contrast changes neutral colors
independently of the selected Neon variant. Favorites retain their gold indicator.

Font sizes use the existing native UI scale. Bounded ranges: heading 18–36,
menu 16–28, secondary 14–24, footer 12–20 and log 12–24. Fonts are optional,
limited to 4 MiB, and fall back to existing platform fonts if missing/unloadable.
Layout supports padding 6–24, rowGap 0–10, rowScale 0.75–1.5, contentInset
0.025–0.20, gameTop 0.10–0.35, and fractional illustrationX/Y/Width/Height.
Illustrations remain clipped to the existing available content region.
Omitted properties preserve the existing geometry. Themes must still be checked
at their intended resolution; configurable metrics are not a constraint solver.

Assets can use their existing relative names directly under the theme directory,
or up to 256 explicit `<asset>` mappings. Absolute paths and parent traversal
are rejected. Resolution order: explicit mapping, selected theme file, default
file. Missing/corrupt image and WAV overrides fall back per file. Existing
texture caches still own decoding and cached alpha bounds. Candidate paths are
cached (including misses); switching theme invalidates relevant texture/text
caches and font handles. Nothing is scanned or decoded on unchanged frames.

Existing paths include `icons/systems/ID.png`, `systems/ID/console.png`,
`systems/console-artwork.xml`, equivalent Activity/Tools art, quick-info/volume
icons, `sounds/*.wav` and `music/menu.mod`. Console-artwork XML retains its native
alias/preview convention. WAV replacement is deferred until the current cue
finishes; the renderer does not interrupt the audio callback to decode files.

A theme can declare up to 32 background tracks. The first is the default, and the launcher remembers the selected track per theme. Use relative paths and unique IDs. Set `inheritSounds="false"` to use only the WAVs provided by the theme. Place these in `sounds/` or map them with an asset entry. Custom themes without a soundtrack can still play music from `GAMES/bgm` when that source takes priority. Bundled palettes share the Neon Red soundtrack.

The launcher keeps screen effects (Off, Scanlines, CRT), animation settings, and navigation hints under **Appearance → Interface**. **Audio** controls whether sounds and background music play, volume, and the priority of `GAMES/bgm`.

Manifests are limited to 64 KiB. Invalid schema/color/metric/path values are
rejected before applying; missing/invalid selected themes fall back at startup.
Theme names are data, never commands or download URLs.

## Legacy Art Book Water assets

The retired `art-book-water-native` adapter imported the existing licensed logos
and Oxygen font from the maintainer's Art Book Water theme. Original license,
credits, font license, source revision and source-file hashes accompany it in
`IMPORT.json`. Twenty configured systems have converted alpha-PNG logos; DOS
uses the normal native fallback. Native RetroRun navigation, console blueprints,
menus and input remain intact. This is not an EmulationStation XML interpreter.

To regenerate explicitly from an existing source checkout:

```sh
python3 tools/import-art-book-water.py --source /path/to/es-theme-art-book-water \
  --systems /path/to/es_systems.cfg --output /path/to/new-theme \
  --raster /path/to/build/theme-raster
```

The build-test raster utility validates bounded SVG input, preserves aspect ratio
and converts to alpha PNG. The importer refuses an existing output directory,
retains source attribution and never fetches assets or executes theme XML/scripts.
Full ES layouts, custom shaders, videos and arbitrary ES animations remain outside
this native adapter.

## Neon choices and accessibility

The chooser presents **Neon Red** (the stable `default` ID), **Neon Green** and
**Neon Blue**. The former Art Book Water adapter and High contrast theme are
hidden from the chooser; their resources/notices remain available for attribution.
An old adapter selection migrates to Neon Red; an old High contrast selection
migrates to Neon Red with contrast enabled.

**High contrast: ON/OFF** is an independent setting in the Theme menu. It changes neutral text,
panel and background colors while retaining the selected Neon accents and artwork
color. Settings persist the base `nativeTheme` plus a separate `highContrast`
boolean. Switching color preserves the accessibility preference.

## Additional palettes and preview

Amber, Game Boy, Outrun and Pip-Boy supplement the three Neon palettes. Game Boy
uses an intrinsic LCD contrast palette (`<highContrast own="true"/>`), so enabling
contrast retains its light green background. On other palettes the accessibility
option changes neutral colors while retaining theme accents. Fresh installations
enable contrast; existing saved preferences take precedence.

The chooser shows a live palette preview without applying it. See
[Settings navigation](settings-navigation.md) for categories and controls.

Themes are ordered alphabetically by their displayed name. High contrast is a separate toggle in Settings > Appearance > Theme, outside the palette chooser; it preserves the selected theme. Cover changes use a fixed-size crossfade without zoom.

Selecting a launcher theme asks before saving and explains its effect on FE.
All eight bundled palettes have matching FE palettes. Settings > System >
RetroRun FE can keep a separate palette or follow the launcher. The independent
`frontendTheme` and launcher `screenEffect` XML nodes survive other settings
saves without changing the shared settings object ABI. Unknown custom launcher
palettes currently use the red FE fallback when following the launcher.

Black&White (`black-white`) reuses the bundled layout and artwork, with a
neutral grayscale palette and grayscale console illustrations. Game covers and
screenshots retain their original colors. Its matching frontend palette also
applies when RetroRun FE follows the launcher theme.

Guida pratica in italiano: [modificare e creare temi](guida-temi.md).

Themes can supply optional illustration sounds as `sounds/artwork-glitch.wav`,
`sounds/artwork-scan.wav` and `sounds/artwork-detail.wav`. A theme can also map
these names to its own WAV files using the asset entries above.
