# Emulator Test Suite

Tools → Emulator Test Suite tests the **normal launch path**, including the
configured core, RetroRun backend and system/core preferences. It is useful on a
fresh installation with an empty game library. No test ROMs are bundled in the
image or added to the ordinary game library.

Select a system, inspect its test/license and choose **Download & Test**. Inspect
video/audio/controls as appropriate for that particular program, wait at least
five seconds, then exit using the usual RetroRun controls. **Test Again** works
offline after SHA256 verification. **Delete Test ROM** removes only the selected
test payload. Systems without a verified download or installed compatible core
remain visible as unavailable.

A **TEST PASSED** means only: exec succeeded, the process survived at least five
seconds, it exited with status zero without a signal, and the launcher resumed.
It does **not** certify emulation accuracy or automatically verify video, audio
or controls. A quick exit, abnormal exit or missing execution receipt fails.
Core-file changes invalidate the previous successful status.

**Run All Available Tests** downloads missing tests, verifies them, then launches
one available test per installed system sequentially. Each test still requires
inspection and normal exit by the user; it is not automated gameplay. Download
and preparation failures are recorded and the remaining tests continue. B
cancels background work. Results include failures, core, runtime and exit status.

## Architecture

- `testsuite/TestCatalog`: bounded JSON catalog parsing using the existing OS
  JSON parser, metadata validation, streaming OpenSSL SHA256.
- `HttpsStream`: shared HTTPS streaming transport also used by Internet Archive;
  no shell, new HTTP library or resident service.
- `testsuite/TestDownload`: bounded `.part` download, one retry, connect/transfer
  timeouts, SHA256 of package and extracted payload, exact ZIP-member extraction
  with the existing libarchive, atomic same-directory rename. Cancellation or
  errors do not publish unverified files. Existing verified files are reused.
- `testsuite/TestService`: on-demand OS worker, discovery, core availability,
  persistent batch/results and normal `CoreServiceClient::query("prepare")`.
- `ApplicationEmulatorTests`: existing controller menus, confirmations, progress
  and service IPC; no ROM discovery/network/core configuration logic in the UI.
- Existing `LauncherSession`/`SessionRunner`: same emulator exec/GUI handoff as
  normal games, with an optional numeric execution receipt. No second emulator
  runner and no launcher rendering during gameplay.

Installed catalog: `/usr/share/retrorun/test-roms.json`.
Downloads: `<GAMES>/.retrorun/test-roms/<system>/<entry-id>/<filename>`.
State: `<launcher-configuration>/test-suite/` (`results.xml`, temporary batch and
execution records). Log: `emulator-tests.log` in that directory, also accessible
from Tools → Logs. Files and directories are created only when this feature is
used. The normal launcher startup performs no catalog/download request.

## Catalog format (version 1)

The top level contains `version` (schema), `catalog_version`, `notice`, and an
`entries` array. Every entry has a unique safe `id`, configured `system` ID,
`name`, `description`, `type`, `author`, `version`, `license`, `license_url`,
`license_notice`, `source`, `download`, `file`, `archive`, `sha256`,
`payload_sha256`, and `max_bytes`. ZIP entries also require an exact `member`.
`license_notice` is preserved beside the downloaded ROM as `LICENSE.txt`.

Types: `test`, `homebrew`, `shareware`, `freeware`, `open_source`. The backend is
shared; a separate Free Games catalog/menu is intentionally not provided yet.
`archive` is `none` or `zip`. `sha256` hashes the original downloaded package;
`payload_sha256` hashes the exact ROM/WAD extracted or downloaded. `max_bytes`
bounds both the download and extracted payload, with a hard ceiling of 256 MiB.
Invalid/missing license, HTTPS source/download or checksums makes an entry
unavailable. SHA256 is checked again before launching.

Optional `recommended_core` is descriptive; it does not override the user's
configured core. `bios_requirement` is descriptive; normal firmware validation
still applies. BIOS files are never downloaded. Optional `architectures` filters
against the current machine; device-specific entries are conservatively
unavailable until a reliable device identity contract is added.

`launch_arguments` is reserved in the schema: nonempty values are currently
unavailable, rather than bypassing the normal core manager or permitting catalog
arguments to replace its ROM/config/save paths. Use the existing system/core
settings for runtime configuration.

An entry may instead contain `unavailable_reason` and known legal/source metadata
without a download. This documents missing upstream binaries honestly.

### Adding a test or another system

1. Verify the **original author's** license, including every bundled dependency
   or asset. Retain the required notice and original source/license URLs.
2. Download an immutable upstream release/commit URL; inspect the actual package
   and intended ROM, calculate both SHA256 hashes locally.
3. Add an entry using the exact existing system ID (for example `snes`), a unique
   ID such as `author-video-test-snes`, filename and hashes. Do not copy guessed
   example URLs/hashes into the production catalog.
4. For ZIPs specify only the intended regular-file member, never a directory,
   symlink, encrypted entry or automatic installation script.
5. Run `test-catalog`, `test-download`, `emulator-test-service` and
   `application-emulator-tests`; manually test the real core/device.

Illustrative unavailable entry for a future SNES source (not a download):

```json
{"id":"future-snes-test","system":"snes","name":"SNES test",
 "type":"test","unavailable_reason":"Original source and permission pending"}
```

The parser is independent of the catalog location. A future remote catalog must
verify authenticity/signatures **before** replacing the built-in catalog input.
No remote catalog endpoint, automatic remote update or pretend signature scheme
is implemented. Built-in fallback remains mandatory.

## Verified initial sources (2026-10-29)

The canonical manifest contains the exact immutable URLs and all hashes.

| System | Test | Permission |
|---|---|---|
| NES | Brad Smith `dac_square.nes` | Author's explicit permission to redistribute and modify for any purpose; not mislabeled MIT |
| Game Boy | Gekkio Mooneye `acceptance/instr/daa.gb` | MIT, notice preserved |
| Game Boy Color | Matt Currie CGB Acid2 v1.1 | MIT, including its pinned mgblib dependency |
| GBA | Julian Smolka ARM instruction test | MIT, notice preserved |
| DOOM | Freedoom Phase 1, v0.13.0 | BSD-3-Clause; unavailable until a compatible DOOM system/engine exists |

Primary license evidence:

- [Brad Smith original README](https://github.com/bbbradsmith/nes-audio-tests/blob/99ef107f3f3ffe19f72937507ca0820a4f5c34cd/README.md).
- [Mooneye original LICENSE](https://github.com/Gekkio/mooneye-test-suite/blob/31510e12eea6286d36eea060a6adde755e1067aa/LICENSE)
  and [author's binary directory](https://gekkio.fi/files/mooneye-test-suite/).
- [CGB Acid2 original LICENSE](https://github.com/mattcurrie/cgb-acid2/blob/v1.1/LICENSE), [official release](https://github.com/mattcurrie/cgb-acid2/releases/tag/v1.1) and [mgblib MIT license](https://github.com/mattcurrie/mgblib/blob/5d829bf2ffa1447dcfd63c5dab2c44488632617e/LICENSE).
- [GBA tests original LICENSE](https://github.com/jsmolka/gba-tests/blob/a7113b67e63f83a9b321696ddd7042ccfad6c881/LICENSE).
- [Freedoom v0.13.0 license](https://github.com/freedoom/freedoom/blob/v0.13.0/COPYING.adoc)
  and [official release](https://github.com/freedoom/freedoom/releases/tag/v0.13.0).

AV-test-roms is MIT ([original source](https://github.com/stoatworks-labs/av-test-roms/tree/ab342a15fd805d29f8500ac258ec06b3e1a6f720)), but no original published ROM binaries/releases
were available during verification. Its seven requested platform entries are
therefore unavailable; no mirror or fabricated binary URL is used. GB Mooneye's
selected binary has a DMG header, so it is not advertised as a GBC-specific test.
Blargg tests and DOOM shareware are omitted because an adequate original
redistribution/package license was not established in this implementation.
Freedoom is not represented as a DOS game: a WAD is not a DOS executable.

### SHA256

- `nes-dac-square` package: `e660546235108b21b76e9f1e23d06b7986c0637db5bed1697c9fed6316b82f4c`
  payload: `e660546235108b21b76e9f1e23d06b7986c0637db5bed1697c9fed6316b82f4c`

- `gba-arm` package: `77ee88662552bdc885c1080c0172ff119d54db791bd73b21808cf1ff1fe5b40e`
  payload: `77ee88662552bdc885c1080c0172ff119d54db791bd73b21808cf1ff1fe5b40e`

- `gb-mooneye-daa` package: `18aa29462dfe1fcd32a2cb3621733abdc72410074918b9245aa99a6920f7d3f2`
  payload: `1498d92d70592a07a2493ef764609916616f0b023b21408189e277201e6c14c1`

- `freedoom-phase1` package: `3f9b264f3e3ce503b4fb7f6bdcb1f419d93c7b546f4df3e874dd878db9688f59`
  payload: `7323bcc168c5a45ff10749b339960e98314740a734c30d4b9f3337001f9e703d`

- `cgb-acid2` package and payload: `197fb0bcec544f0400527fc707e0a94f55435974986e6986b424ace5de81720e`

## Validation and remaining checks

Native Linux and RG351MP ARM builds were exercised. Fourteen focused regression
checks passed, including the normal core manager/game launcher/session runner,
Internet Archive (including legacy publication), backup UI, Logs and navigation.
The suite adds catalog/checksum, download/retry/cancel/ZIP, worker result/batch and
640×480 controller UI tests. The UI fixture uses a synthetic process and ROM,
returns through the real supervisor after five seconds, and checks that activity
history stays untouched. This is not a physical emulator/hardware accuracy test.

The real system-service downloader fetched and verified all four NES/GB/GBC/GBA
payloads from their original public URLs; Freedoom's official package and WAD
were separately downloaded and hashed during catalog verification. No real ROM
payload is stored in this repository.

Remaining: physical RG351MP acceptance, original AV-test-roms binary publication,
a compatible installed DOOM engine, a separate optional Free Games menu, signed
remote catalog updates, typed per-test launch arguments and device restriction
resolution. Existing compiler warnings in unrelated headers/renderers are not
part of this feature. No new runtime dependency or automatic commit/push.
