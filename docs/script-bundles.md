# User-imported script bundles

Tools -> Scripts keeps the built-in confirmed macOS metadata cleanup and discovers
local user-added bundles in `scripts/` under the selected game-storage root.
The menu's Import scripts entry reports the actual directory. Without configured
storage, the launcher configuration directory is the fallback root. Discovery is
on demand; no background scans or downloads. The directory is created on explicit
entry and is provisioned in GAMES by new OS images.

Each bundle is a directory with an ASCII letters/digits/dash/underscore filename,
containing `script.xml` and a POSIX shell entry point. For example:

```xml
<script name="My utility" version="1.0" entry="run.sh"
        interpreter="sh" description="Description shown before execution"/>
```

Name, version and entry are required. Interpreter defaults to `sh`; this first
implementation supports POSIX `/bin/sh` only, not Python/bash or native binaries.
Entry paths may be relative subpaths, with no traversal or symlink components.
The manifest and entry must be regular files. Bounds: 8 KiB manifest, 4 MiB entry,
512 scanned bundles and bounded metadata/output. Invalid bundles are omitted.
The manifest validates structure; it is not a signature or a trust guarantee.
Only import utilities you intend to execute with the launcher's OS privileges.

GAMES remains `noexec,nodev,nosuid`, with its existing file permissions. A confirmed
run invokes `/bin/sh` with an argument array referencing an already opened script
descriptor, and uses the bundle as its working directory. No command string is
constructed. The script need not acquire an executable bit on exFAT. Bundles may
access files relative to their working directory. The entry script is structural
text validation, not a shell syntax audit or a sandbox.

Selecting a bundle displays name, version and description with Run/Cancel;
Cancel is the default. The backend revalidates a manifest/stat fingerprint at
execution so changes after discovery require another confirmation. Stdout/stderr
are captured as text, not interpreted as UI commands, and displayed with exit
status. Output is bounded to 64 KiB; exceptionally long output is truncated.
The UI displays at most 260 bounded text segments, marking additional output
as truncated. No script input or interactive terminal is provided yet. B cancels the job and
its process group; completion also stops background descendants. Utilities must
be finite on-demand tasks, not daemons. Execution has a five-minute backend limit.

The OS service owns manifest parsing, validation, execution and capture through
`scripts-list` and `scripts-run`. The SDL launcher only presents this information
and sends the selected ID/fingerprint. No interpreter, shell execution or bundle
manifest parser is added to the GUI.

The optional BIOS and Archive.org-manual bundles are **not** included. They must
remain outside every project repository, commit/push, source export and OS image.
This generic runner is not their implementation, nor does it provide the later
controller-based multi-system selection protocol. Those integrations remain
separate work; no copyrighted firmware or manual is shipped.
