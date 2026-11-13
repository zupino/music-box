// SPDX-License-Identifier: MIT
#ifndef MUSIC_BOX_MIDI_H
#define MUSIC_BOX_MIDI_H

#include "config.h"
#include "rt_queue.h"
#include "volume.h"
#include "record_button.h"

#include <pthread.h>
#include <stdatomic.h>
#include <stdbool.h>

typedef struct {
    pthread_t thread;
    atomic_bool running;
    bool thread_started;
    MusicBoxConfig config;
    MusicBoxCommandQueue *commands;
    MusicBoxVolume *volume;
    /* Long-press tracking. Only the MIDI thread touches these. */
    uint64_t pad_press_milliseconds[MUSIC_BOX_LOOP_COUNT];
    bool pad_held[MUSIC_BOX_LOOP_COUNT];
    bool pad_hold_sent[MUSIC_BOX_LOOP_COUNT];
    /* Pads whose Note On went to the synthesizer, so the matching Note Off
       follows it even if the mode knob moves while the pad is down. */
    bool pad_forwarded[MUSIC_BOX_LOOP_COUNT];
    /* Last semantic value sent for each continuous editor. MIDI controllers
       commonly repeat CC values, which must not crowd pad gestures out of the
       real-time queue. */
    uint8_t last_control_value[4];
    bool control_value_sent[4];
    MusicBoxMode mode;
    MusicBoxRecordButton record_button;
    bool record_button_command_pressed;
    MusicBoxRecordingSource selected_recording_source;
} MusicBoxMidi;

bool music_box_midi_start(MusicBoxMidi *midi,
                          const MusicBoxConfig *config,
                          MusicBoxCommandQueue *commands,
                          MusicBoxVolume *volume);
void music_box_midi_stop(MusicBoxMidi *midi);

#endif
