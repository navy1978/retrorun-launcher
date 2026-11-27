#ifndef RETRORUN_EMERGENCY_EXIT_INPUT_H
#define RETRORUN_EMERGENCY_EXIT_INPUT_H

#ifdef __linux__
#include <dirent.h>
#include <linux/input.h>
#include <sys/ioctl.h>

enum { emergency_hold_ms = 1500, emergency_sample_ms = 50 };
#define INPUT_WORD_BITS (sizeof(unsigned long) * 8)
#define INPUT_KEY_WORDS ((KEY_MAX + INPUT_WORD_BITS) / INPUT_WORD_BITS)

struct emergency_pad {
    int fd;
    const unsigned *buttons;
    int armed;
    long long pressed_at;
};

enum { emergency_button_count = 4 };
static const unsigned standard_chord[emergency_button_count] = {BTN_TL, BTN_TR, BTN_THUMBL, BTN_THUMBR};
// RG351P/M OSH PB: SDL maps button 9 (physical R3) to Guide.
static const unsigned osh_pb_chord[emergency_button_count] = {BTN_WEST, BTN_Z, BTN_TL2, BTN_TR2};

static int emergency_buttons(const unsigned long *keys, const unsigned *buttons)
{
    for (size_t i = 0; i < emergency_button_count; ++i) {
        const unsigned key = buttons[i];
        if (!(keys[key / INPUT_WORD_BITS] & (1UL << (key % INPUT_WORD_BITS))))
            return 0;
    }
    return 1;
}

static size_t emergency_open_pads(struct emergency_pad *pads, size_t capacity)
{
    DIR *directory = opendir("/dev/input");
    if (!directory) return 0;
    size_t count = 0;
    struct dirent *entry;
    while (count < capacity && (entry = readdir(directory))) {
        if (strncmp(entry->d_name, "event", 5) != 0) continue;
        int fd = openat(dirfd(directory), entry->d_name, O_RDONLY | O_NONBLOCK | O_CLOEXEC);
        if (fd < 0) continue;
        unsigned long keys[INPUT_KEY_WORDS] = {0};
        struct input_id id = {0};
        const unsigned *buttons = standard_chord;
        if (ioctl(fd, EVIOCGID, &id) == 0 && id.vendor == 0x1209 && id.product == 0x3100)
            buttons = osh_pb_chord;
        if (ioctl(fd, EVIOCGBIT(EV_KEY, sizeof(keys)), keys) >= 0 && emergency_buttons(keys, buttons))
            pads[count++] = (struct emergency_pad){.fd = fd, .buttons = buttons, .pressed_at = -1};
        else close(fd);
    }
    closedir(directory);
    return count;
}

static int emergency_held(struct emergency_pad *pad, long long now, int pressed)
{
    if (!pressed) {
        pad->armed = 1;
        pad->pressed_at = -1;
    } else if (pad->armed) {
        if (pad->pressed_at < 0) pad->pressed_at = now;
        if (now - pad->pressed_at >= emergency_hold_ms) return 1;
    }
    return 0;
}

static int emergency_requested(struct emergency_pad *pads, size_t count)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) != 0) return 0;
    const long long milliseconds = (long long)now.tv_sec * 1000 + now.tv_nsec / 1000000;
    for (size_t i = 0; i < count; ++i) {
        unsigned long keys[INPUT_KEY_WORDS] = {0};
        if (ioctl(pads[i].fd, EVIOCGKEY(sizeof(keys)), keys) < 0) {
            pads[i].armed = 0;
            pads[i].pressed_at = -1;
            continue;
        }
        if (emergency_held(&pads[i], milliseconds, emergency_buttons(keys, pads[i].buttons))) return 1;
    }
    return 0;
}
#endif
#endif
