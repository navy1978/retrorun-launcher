# Automatic/manual save states and screenshot identity

Manual slots retain their existing paths: `ROM.rrstate.auto`, `...auto1`,
`...auto2` (or the existing Flycast-specific prefix). No legacy files are renamed,
deleted or automatically migrated. The historical `.auto` name is retained for
manual slot 1 because older versions used it for both purposes.

New automatic saves use `ROM.rrstate.auto.latest`. `--resume-slot 4` explicitly
selects that latest session; slots 1–3 remain manual. Starting a new game skips
loading while permitting the configured automatic save to update `.latest` on
exit. It never overwrites a manual slot. The existing auto-save option still
controls whether an automatic state is written.

Runtime-written adjacent `.identity` files use bounded versioned `RRIDENTITY1`
records containing actual core-binary fingerprint, ROM path/stat identity,
architecture, byte count, state-buffer fingerprint and kind. Writes use a synced
temporary file and rename. Hashing is streaming/buffer-based, not another copy
of the serialized state in RAM. The launcher backend and runtime share the format.

The chooser distinguishes Compatible / Unverified / Incompatible. Only a verified
compatible state is recommended; unknown legacy states default to Start new game
and require a separate explicit confirmation. Known core/platform/ROM mismatches
are refused. Runtime additionally checks available byte-count/fingerprint evidence
before deserialization. Unverified states are never silently auto-loaded.

These fingerprints detect accidental changes, not malicious inputs. They are not
cryptographic signatures and cannot establish that an untrusted core state is
safe. ROM identity uses canonical path, file size and nanosecond mtime/ctime,
not a full-content hash. Moving/replacing content deliberately makes identity
conservative. CUE/GDI/M3U refer to external tracks without a track manifest, so
content compatibility remains Unverified; known core/platform mismatches and
state integrity are still checked. Core serialization changes not reflected in
its binary, runtime ABI changes and manually edited metadata cannot be ruled out.

Screenshots receive an identity sidecar only after successful runtime capture,
with the actual ROM path and screenshot kind/size. Activity loads bounded
sidecars for the retained gallery once on refresh. Matching filenames alone
never create an association. Legacy captures keep their filename display; a
record with stale size or wrong kind is ignored. Only one selected screenshot
texture is decoded. This does not add a per-frame scan or a new game index.
