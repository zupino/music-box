// SPDX-License-Identifier: MIT
#ifndef MUSIC_BOX_RECORD_BUTTON_H
#define MUSIC_BOX_RECORD_BUTTON_H
#include "config.h"
typedef struct {
    int fd;
    bool initialized, candidate, stable, armed, pressed;
    uint64_t changed_at;
    uint32_t debounce_ms;
} MusicBoxRecordButton;
bool music_box_record_button_open(MusicBoxRecordButton *button, const MusicBoxConfig *config);
/* Pure debounce state machine, also used by hardware-independent tests. */
void music_box_record_button_sample(MusicBoxRecordButton *button, bool pressed, uint64_t now);
void music_box_record_button_poll(MusicBoxRecordButton *button, uint64_t now);
void music_box_record_button_close(MusicBoxRecordButton *button);
#endif
