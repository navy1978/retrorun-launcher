# Reviewed system, core and firmware catalog

The baseline is the 13-system RetroRun OS profile. `catalog/SystemCatalog.h`
is the small shared table used by firmware preflight and scraper database
resolution. It identifies shipped cores, not every optional compatible core.
Actual `/storage/cores` overrides still resolve through GameLauncher; unknown
alternative filenames are not assigned invented BIOS requirements.

| System | Shipped core | Scraper identity | Firmware policy |
| --- | --- | --- | --- |
| GB | Gambatte | SHA-1 | Optional boot ROM |
| GBC | Gambatte | SHA-1 | Optional boot ROM |
| GBA | mGBA | SHA-1 | Optional boot ROM/HLE |
| NES | FCEUmm | SHA-1 / validated iNES payload | None for .nes; FDS not configured |
| SNES | Snes9x 2010 | SHA-1 | No mandatory system BIOS for ordinary cartridges |
| Mega Drive | Genesis Plus GX | SHA-1 | Optional startup ROM |
| Master System | Genesis Plus GX | SHA-1 | Optional boot ROM |
| Game Gear | Genesis Plus GX | SHA-1 | Optional boot ROM |
| 32X | PicoDrive | SHA-1 | No mandatory system BIOS for 32X cartridges |
| Atari 2600 | Stella | SHA-1 | None |
| PlayStation | PCSX-ReARMed | SYSTEM.CNF serial | External BIOS recommended; HLE fallback |
| Mega CD | Genesis Plus GX | Boot product number | Regional BIOS required |
| Dreamcast | Flycast 2022 Low-End | IP.BIN product number | HLE fallback when external BIOS absent |

All 13 pinned Libretro RDB URLs and corresponding Libretro Thumbnails
repositories were checked on 2026-10-20. Automated synthetic end-to-end tests
exercise all 13 pipelines, independent of commercial game assets. This does not
guarantee every dump/format/revision has an unambiguous database record or artwork.
General RetroRun historical support for other core families is not a claim that
those cores are shipped or tested on this image. Add profile/core/firmware/format
coverage and hardware checks together when expanding it.

## Firmware preflight

Checks run only when launching a game, before display/process handoff. They use
GameLauncher's actual resolved core path and effective BIOS/system directory.
RetroRun defaults its system directory to `.` relative to the child working
folder; explicit `-d` overrides it. Trusted legacy shell commands keep owning
their existing configuration. The UI consumes a structured warning only.

For PCSX-ReARMed, search the configured folder for readable 512 KiB BIOS
candidates with the same startup/PS-compatible signature gate as the pinned core,
including renamed files; ignore Unirom like the core. Suggested names include
scph5500.bin, scph5501.bin and scph5502.bin. A missing candidate warns that HLE
may reduce compatibility; it is not labeled mandatory.

For Genesis Plus GX Mega CD, detect readable 128 KiB candidates named bios_CD_E.bin,
bios_CD_U.bin or bios_CD_J.bin. These are regional alternatives, not three files
required simultaneously. If none exists, warn. If a candidate exists, this initial
preflight does not claim to validate the correct region for compressed media or
forced core-region options. It checks presence/size/readability, not BIOS checksum
or authenticity. Wrong region, corrupted contents, optional forced BIOS-boot modes
and special cartridge/add-on firmware can still require core-specific handling.

No mandatory warnings for optional GB/GBC/GBA/Flycast boot ROMs. No BIOS files are
bundled, searched online or downloaded. The warning lists expected filenames and
the real directory, offers horizontal OK/Cancel, defaults to Cancel and requires
explicit OK to launch anyway. It applies equally to normal games and Favorites
through the existing common launch path, preserving selections and loaded data.

## Inspected sources

- [RetroRun GET_SYSTEM_DIRECTORY](https://github.com/navy1978/retrorun): actual -d/system directory behavior inspected in the local source.
- [Pinned PCSX-ReARMed BIOS discovery](https://github.com/libretro/pcsx_rearmed/blob/da2cb8ecd17fd0932ab6d94774c0522beebce6e3/frontend/libretro.c).
- [Pinned Genesis Plus GX BIOS names](https://github.com/libretro/Genesis-Plus-GX/blob/2d7131c5efa606f649d36e1685a8ca47c24f31b3/libretro/libretro.c).
- [Pinned Flycast HLE fallback](https://github.com/navy1978/flycast2022-lowend/blob/f254ccf92d2eda240c1d3ae9df6a29caf13c648a/core/nullDC.cpp).
- [Libretro core information](https://github.com/libretro/libretro-core-info).
- [Pinned Libretro databases](https://github.com/libretro/libretro-database/tree/12c21cf79f1e20eff6ac68b80875816c717d0a7a/rdb).
- [Libretro serial matching rationale](https://github.com/libretro/libretro-database#database-structure).
- [libchdr source and backports](../third_party/libchdr/UPSTREAM.md).

## Build and tests

Use the existing Linux dependencies and RG351MP SDK:

```sh
cmake --build <native-build> -j4
cd <native-build>
ctest --output-on-failure
cmake --build <sdk-build> -j4
```

`firmware-check-tests` uses temporary synthetic files. `disc-identity-tests`
constructs minimal CHD/CUE/GDI/CDI/PBP/M3U fixtures and exercises serial conflicts,
missing/corrupt files, path traversal, cancellation and all 13 scrape pipelines.
`options-menu-tests` verifies Cancel/default/explicit continuation and rendering
at 320x240, 640x480 and 1280x720. No ROM/BIOS downloads are required for these tests.

Optional read-only diagnostic: build target `disc-probe`, then run
`disc-probe <system> <image> [database.rdb]`. It neither launches the game nor
changes metadata. Real-media and physical warning/launch-return tests remain
necessary before shipping a new image.
