# Storage UI capabilities

`model/DeviceCapabilities.h` is the shared hardware-topology lookup. Device names
come from the OS `DEVICE_NAME` environment; other Linux integrations can fall
back to the device-tree model. The fallback is read once, never during rendering.
RG351P/M have one slot; RG351MP/V, RG353 variants, RG503 and RG552 have two.
Unknown models do not offer physical-card preparation. This table describes
hardware and does not itself add firmware support for new boards.

The BIOS chooser and Scripts > Prepare SD2 use these capabilities. Startup SD2
probing and the preparation dispatcher use the same guard, so hiding a row does
not leave a keyboard path that can invoke it. Available BIOS sources are mapped
by ID rather than fixed row positions.

On a single-slot device, an old saved `biosStorage=sd2` preference falls back to
the selected game storage when no secondary volume exists. The preferences file
is not silently rewritten, allowing the card to be moved back to another model.
A genuinely mounted secondary/external volume remains available, labelled
External storage on P/M; its discovery, read-only consent and data projection
are preserved. Slot capabilities and mounted volumes are separate concepts.

Tests cover the model lookup, external-volume discovery and the real GUI with
synthetic P/M/MP cards, BIOS choices, legacy preferences and script menu actions.
All card preparation helpers in GUI tests are fake; no real disks are accessed.
