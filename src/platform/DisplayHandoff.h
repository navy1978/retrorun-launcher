#pragma once

// Clear the Linux fbdev fallback after KMS has presented the launcher. The boot
// splash remains visible until then; subsequent DRM handoffs fall back to black.
// Other video drivers/platforms are a no-op. No process, image or retained buffer.
bool clearBootFramebuffer(const char* videoDriver);
