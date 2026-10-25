# Optional BIOS installer bundle

Requested 2026-10-24. This document records integration requirements, not an
implemented downloader or an installed script. The generic POSIX-shell bundle
runner is implemented as a candidate; see [bundle format](script-bundles.md).
The external BIOS bundle and its controller-driven system-selection protocol
are still pending.

The maintainer requires both the BIOS and Archive.org manual bundles to remain
outside every project repository. Develop and deliver them in separate external
directories, never commit or push their code/manifests, and exclude them from
source exports and factory images. Project repositories may contain the generic
Scripts infrastructure and these integration requirements only.

## Import and interaction

- Copy an optional bundle into `scripts/` at the root of the GAMES partition.
  The mount point must come from the OS storage service, not a fixed device node.
- Require the same validated name/version and bundle-local entry point as other
  user scripts. A manifest identifies a utility; it does not establish trust.
- Discover the bundle under Tools -> Scripts. Before execution, show its name
  and version and ask for confirmation using existing dialogs.
- Present controller-selectable systems from the current system configuration.
  Users may choose one or several systems; never silently select every system.
- Show the plan: target BIOS directory, missing files and total download bytes.
  Already valid files are reported separately. Permit cancellation.
- The launcher displays choices/progress/results. Discovery, requirement
  resolution, network access, validation and installation belong to the OS
  backend or the explicitly imported utility, not the GUI.

## Selective upstream access

Reviewed the upstream README, `install.py` and `install/retroarch.json` at
<https://github.com/Abdess/retrobios> on 2026-10-24; main resolved to
`0c77ef074efa04fca8f27ce958b1af776bdcf9e0` during inspection. No BIOS was downloaded.

The upstream installer offers `--system`, `--core`, `--region`, `--no-game-data`,
`--dry-run` and `--check`, and downloads individual missing files. Its platform
manifest supplies per-file destinations, source paths, sizes and hashes.
Do not fetch a complete release ZIP or clone the BIOS repository.

Upstream system/core identifiers are not identical to RetroRun's identifiers.
For example Dreamcast maps to `sega-dreamcast`, Saturn to `sega-saturn` and GBA
to `nintendo-gba`; the inspected manifest groups Dreamcast arcade hardware as
`sega-dreamcast-arcade`. Filter Naomi and Atomiswave by their actual firmware
requirements, rather than installing that entire shared group. Do not assume
every alternative core is represented upstream or infer compatibility from a
similar name. Audit these mappings against the exact installed core versions.

Use a reviewed pinned upstream revision for reproducibility. If reusing the
upstream Python installer, first verify Python/version availability and account
for its memory/dependency cost on the OS; never pipe a mutable remote installer
directly into a shell. A smaller backend may consume the data manifest instead.
Neither integration has been selected or implemented yet.

## Installation requirements

- Restrict the plan to requested systems and required/explicitly selected
  optional firmware for their configured cores, with deterministic region choice.
- Reuse the effective BIOS directory from launch configuration, including core
  subdirectories. Do not assume every system uses the same destination.
- Validate manifest fields, relative paths and bounded sizes before downloading;
  reject traversal, symlink escapes and duplicate destination conflicts.
- Check existing size/hash before deciding a file is missing. Preserve valid
  files and ask before replacing a conflicting user file.
- Check space and stream one file at a time into the destination filesystem;
  use a temporary file, verify expected size/hash, then atomically rename.
  Interrupted downloads must not appear installed.
- Keep the feature optional: no automatic execution at boot, no firmware in Git
  or factory images, no background scans, and no firmware in private project
  memory. Handle network failures with a bounded retry and a readable result.

## Acceptance still required

Test selection/cancellation using synthetic firmware, multi-system deduplication,
valid-file skipping, conflicting files, malformed manifests, insufficient space,
failed hash/download, safe paths, and operation on the exFAT GAMES partition.
Verify the controller flow and progress display at 640x480. Upstream metadata
inspection alone is not implementation or hardware validation.
