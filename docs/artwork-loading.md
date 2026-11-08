# Artwork selection and loading

Artwork that has not been requested or is still loading is distinct from a resolved missing-image result. The game list must not render or capture the legacy missing-image panel before its selected record has resolved. This also applies to first entry, asynchronous library completion and transition snapshots.

Selection binds an existing UI texture-cache handle immediately, without filesystem work. A pinned handle remains valid through LRU eviction. The worker subsequently verifies the current original/generated dependencies; its result must match the current ticket and selected path, title, system and original artwork path before display. Obsolete selection results cannot install another game's cover.

A cold selection leaves the artwork area clear while loading. Metadata uses the fitted reference bounds during this interval. Transition snapshots are prepared only for the correct ready texture or a resolved terminal missing-image result, preventing a placeholder from becoming the outgoing side of a crossfade. Original artwork keeps priority over generated covers. Disk cache/decode/generation remain outside rendering; textures are created on the UI thread. The existing short queue, generation debounce, bounded caches, cancellation and dependency invalidation remain in use.

The regression tests exercise first draw before lookup, empty/missing/corrupt input, warm reuse before a worker update, metadata placement, original recovery and existing animation/cache behavior.

## Reference implementations inspected, 2026-11-08

- [ES-DE ImageComponent](https://gitlab.com/es-de/emulationstation-de/-/blob/master/es-core/src/components/ImageComponent.cpp): distinct texture readiness and fade handling; bundled static resources avoid dynamic pop-in.
- [Batocera ImageComponent](https://github.com/batocera-linux/batocera-emulationstation/blob/master/es-core/src/components/ImageComponent.cpp): separate pending texture and readiness-dependent replacement; obsolete asynchronous requests are cancelled.
- [Batocera TextureDataManager](https://github.com/batocera-linux/batocera-emulationstation/blob/master/es-core/src/resources/TextureDataManager.cpp): deduplicated front-priority loading and bounded texture lifecycle.

These inform state handling, not a copied renderer. RetroRun retains one composition worker and SDL2 ownership appropriate for the handheld; no OpenGL or new framework is introduced.
