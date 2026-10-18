#include "DisplayHandoff.h"
#ifdef __linux__
#include <cerrno>
#include <fcntl.h>
#include <linux/fb.h>
#include <strings.h>
#include <sys/ioctl.h>
#include <unistd.h>
#endif

bool clearBootFramebuffer(const char* videoDriver)
{
#ifdef __linux__
    if (!videoDriver || strcasecmp(videoDriver, "kmsdrm") != 0) return true;
    const int fd = open("/dev/fb0", O_WRONLY | O_CLOEXEC);
    if (fd < 0) return false;
    fb_fix_screeninfo info{};
    const bool valid = ioctl(fd, FBIOGET_FSCREENINFO, &info) == 0 &&
        info.type == FB_TYPE_PACKED_PIXELS &&
        (info.visual == FB_VISUAL_TRUECOLOR || info.visual == FB_VISUAL_DIRECTCOLOR) &&
        info.smem_len > 0 && info.smem_len <= 64u*1024u*1024u;
    if (!valid) { close(fd); return false; }
    // Use fbdev's write path. On the RK3326 driver, clearing an mmap does not
    // clear the boot buffer returned by fb_read and restored during DRM handoff.
    const char black[16384]{};
    std::size_t remaining = info.smem_len;
    while (remaining > 0) {
        const auto chunk = remaining < sizeof black ? remaining : sizeof black;
        const ssize_t written = write(fd, black, chunk);
        if (written < 0 && errno == EINTR) continue;
        if (written <= 0) { close(fd); return false; }
        remaining -= static_cast<std::size_t>(written);
    }
    close(fd);
#else
    (void)videoDriver;
#endif
    return true;
}
