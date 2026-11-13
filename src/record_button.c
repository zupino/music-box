// SPDX-License-Identifier: MIT
#include "record_button.h"
#include <errno.h>
#include <fcntl.h>
#include <linux/gpio.h>
#include <stdio.h>
#include <string.h>
#include <sys/ioctl.h>
#include <unistd.h>

bool music_box_record_button_open(MusicBoxRecordButton *button, const MusicBoxConfig *config)
{
    memset(button, 0, sizeof(*button));
    button->fd = -1;
    button->debounce_ms = config->record_button_debounce_ms;
    if (!config->record_button_enabled) return true;
    int chip = open(config->record_button_chip, O_RDONLY | O_CLOEXEC);
    if (chip < 0) goto failure;
    struct gpio_v2_line_request request = {0};
    request.offsets[0] = config->record_button_line;
    request.num_lines = 1;
    (void)snprintf(request.consumer, sizeof(request.consumer), "music-box-record");
    request.config.flags = GPIO_V2_LINE_FLAG_INPUT |
        (config->record_button_active_low
         ? GPIO_V2_LINE_FLAG_ACTIVE_LOW | GPIO_V2_LINE_FLAG_BIAS_PULL_UP
         : GPIO_V2_LINE_FLAG_BIAS_PULL_DOWN);
    int result = ioctl(chip, GPIO_V2_GET_LINE_IOCTL, &request);
    int saved_errno = errno;
    close(chip);
    errno = saved_errno;
    if (result < 0) goto failure;
    button->fd = request.fd;
    fprintf(stderr, "Recording button: %s line %u, debounce %u ms\n",
        config->record_button_chip, config->record_button_line, button->debounce_ms);
    return true;
failure:
    fprintf(stderr, "Recording button unavailable (%s line %u): %s; playback remains available\n",
        config->record_button_chip, config->record_button_line, strerror(errno));
    return false;
}
void music_box_record_button_sample(MusicBoxRecordButton *button, bool pressed, uint64_t now)
{
    if (!button->initialized || pressed != button->candidate) {
        button->initialized = true;
        button->candidate = pressed;
        button->changed_at = now;
    }
    if (now - button->changed_at < button->debounce_ms) return;
    button->stable = button->candidate;
    /* A key held at service startup must be released before it can record. */
    if (!button->stable) button->armed = true;
    button->pressed = button->armed && button->stable;
}
void music_box_record_button_poll(MusicBoxRecordButton *button, uint64_t now)
{
    if (button->fd < 0) return;
    struct gpio_v2_line_values values = {.mask = 1};
    if (ioctl(button->fd, GPIO_V2_LINE_GET_VALUES_IOCTL, &values) < 0) {
        fprintf(stderr, "Recording button read failed: %s; closing active take\n", strerror(errno));
        music_box_record_button_close(button);
        return;
    }
    music_box_record_button_sample(button, (values.bits & 1u) != 0u, now);
}
void music_box_record_button_close(MusicBoxRecordButton *button)
{
    if (button->fd >= 0) close(button->fd);
    button->fd = -1;
    button->pressed = false;
}
