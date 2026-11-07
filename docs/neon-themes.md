# Neon palette variants

Tools → Settings → Theme → Native theme offers Neon Blue and Neon Green alongside the existing red Default theme. The selected native theme ID persists in the existing configuration.

Blue pairs darker cyan-blue focus/illustrations with a lavender accent. Green pairs darker green focus/illustrations with a cool cyan accent. Backgrounds, typography, layout and neutral text remain unchanged.

The two variants contain only a small `theme.xml`, with no duplicate PNG files. The optional `<artwork neon="#RRGGBB"/>` token requests a transformation of dedicated `*/console.png` illustrations when decoded. Red-dominant pixels become the chosen emission color; their neutral component, source intensity and alpha are retained. Gray/white pixels and other hues are unchanged. Brand-logo textures, game covers and status icons are excluded. Themes without this token use the original images unchanged.

Conversion occurs on an artwork cache miss before texture upload. Existing bounded ConsoleArtwork texture caches retain the transformed result. Changing theme clears those caches using the existing theme lifecycle. Stable rendering uses the normal SDL texture draw path: no new per-frame conversion, texture, shader or dependency. There is one temporary conversion surface during loading; there are no persistent three-color copies. First-load conversion cost has not been separately measured on RK3326, so no hardware FPS claim is made.

Tests cover manifest validation, exact color conversion, alpha, neutral/non-red pixels, logo exclusion, tint reset and real UI startup/persistence with both bundled variants. Linux native tests, macOS launcher build and ARM launcher build pass. The variants are installed on the MP for visual review; the existing red selection is preserved. No commit/push of this addition yet.

RetroRun FE now has matching built-in `retrorun-blue` and `retrorun-green` OSD palettes. Applying a native theme exports an allowlisted `RETRORUN_OSD_THEME` ID inherited by the supervised game session. This takes effect at the next game launch, without changing global/core/ROM settings. Older FE binaries ignore the variable; matching FE support is needed. Standalone FE runs keep their configured theme. Other native themes use the existing red RetroRun FE palette.
