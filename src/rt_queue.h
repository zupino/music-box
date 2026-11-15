// SPDX-License-Identifier: MIT
#ifndef MUSIC_BOX_RT_QUEUE_H
#define MUSIC_BOX_RT_QUEUE_H

#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>

#define MUSIC_BOX_QUEUE_CAPACITY 256u

/*
 * Performance mode. It selects what the MPD218 pads do, and the same value
 * identifies the bank that produced a status event. Pad mode owns no bank: its
 * notes go to the synthesizer, and only the display tracks them.
 */
typedef enum {
    MUSIC_BOX_MODE_LOOP = 0,
    MUSIC_BOX_MODE_SAMPLER,
    MUSIC_BOX_MODE_PAD,
    MUSIC_BOX_MODE_MELODY,
    MUSIC_BOX_MODE_FILES,
    MUSIC_BOX_MODE_WAVE
} MusicBoxMode;

#define MUSIC_BOX_MODE_COUNT 6u
#define MUSIC_BOX_DEFAULT_MODE MUSIC_BOX_MODE_WAVE

typedef enum {
    MUSIC_BOX_COMMAND_PAD_PRESS = 1,
    /* Emitted once by the MIDI thread when a pad stays down long enough. */
    MUSIC_BOX_COMMAND_PAD_HOLD,
    MUSIC_BOX_COMMAND_PAD_RELEASE,
    MUSIC_BOX_COMMAND_SET_TEMPO,
    MUSIC_BOX_COMMAND_SET_MODE,
    MUSIC_BOX_COMMAND_SELECT_LOOP,
    MUSIC_BOX_COMMAND_SELECT_SAMPLE,
    MUSIC_BOX_COMMAND_SET_TRIM_START,
    MUSIC_BOX_COMMAND_SET_TRIM_END,
    MUSIC_BOX_COMMAND_SET_RECORDING_SOURCE,
    MUSIC_BOX_COMMAND_RECORD_BUTTON_PRESS,
    MUSIC_BOX_COMMAND_RECORD_BUTTON_RELEASE,
    MUSIC_BOX_COMMAND_STOP_ALL_LOOPS,
    /* Pad-mode K4 changed the live SoundFont program. */
    MUSIC_BOX_COMMAND_SET_PAD_PROGRAM,
    MUSIC_BOX_COMMAND_SET_WAVE_PARAMETER
} MusicBoxCommandType;

typedef enum {
    MUSIC_BOX_RECORD_MICROPHONE = 0,
    MUSIC_BOX_RECORD_MONITOR
} MusicBoxRecordingSource;

typedef struct {
    MusicBoxCommandType type;
    uint8_t slot;
    uint8_t mode;
    uint8_t value;
    uint8_t recording_source;
    uint32_t tempo_millibpm;
} MusicBoxCommand;

typedef enum {
    MUSIC_BOX_EVENT_RECORD_ARMED = 1,
    MUSIC_BOX_EVENT_RECORD_STARTED,
    MUSIC_BOX_EVENT_RECORD_FINISHED,
    MUSIC_BOX_EVENT_LOOP_STOP_ARMED,
    MUSIC_BOX_EVENT_LOOP_STOP_CANCELLED,
    MUSIC_BOX_EVENT_LOOP_STOPPED,
    MUSIC_BOX_EVENT_LOOP_FULL,
    /* A slot began or stopped sounding: a sampler one-shot, or a pad-mode
       note being held. Loops use the RECORD_FINISHED and LOOP_STOPPED pair. */
    MUSIC_BOX_EVENT_SLOT_STARTED,
    MUSIC_BOX_EVENT_SLOT_FINISHED,
    MUSIC_BOX_EVENT_TEMPO_CHANGED,
    MUSIC_BOX_EVENT_MODE_CHANGED,
    MUSIC_BOX_EVENT_BEAT,
    MUSIC_BOX_EVENT_LOOP_SELECTED,
    MUSIC_BOX_EVENT_SAMPLE_SELECTED,
    MUSIC_BOX_EVENT_SAMPLE_ASSIGNED,
    MUSIC_BOX_EVENT_SAMPLE_ASSIGN_FAILED,
    MUSIC_BOX_EVENT_SAMPLE_TRIMMED,
    MUSIC_BOX_EVENT_TRIM_CHANGED,
    MUSIC_BOX_EVENT_SAMPLE_BANK_FULL,
    MUSIC_BOX_EVENT_RECORDING_BUSY,
    /* Startup-only UI reconstruction. These deliberately differ from live
       edit events so restored state is not written back to disk immediately. */
    MUSIC_BOX_EVENT_RESTORED_SAMPLE,
    MUSIC_BOX_EVENT_RESTORED_LOOP,
    MUSIC_BOX_EVENT_SAMPLE_DELETED,
    MUSIC_BOX_EVENT_PAD_PROGRAM_CHANGED,
    MUSIC_BOX_EVENT_WAVE_PARAMETER_CHANGED,
    MUSIC_BOX_EVENT_RECORDING_SOURCE_CHANGED,
    MUSIC_BOX_EVENT_RECORD_CANCELLED,
    /* value: 0 cancels, 1 selects slot, 2 selects all samples. */
    MUSIC_BOX_EVENT_FILES_PROMPT,
    /* value: mask of sample slots; archive_busy protects buffers until joined. */
    MUSIC_BOX_EVENT_ARCHIVE_REQUEST,
    /* value: 0 save error, 1 saved, 2 empty, 3 busy, 4 deleted, 5 saving. */
    MUSIC_BOX_EVENT_FILES_NOTICE
} MusicBoxEventType;

typedef struct {
    MusicBoxEventType type;
    uint8_t slot;
    /* MusicBoxMode of the bank that produced the event. */
    uint8_t bank;
    uint64_t value;
} MusicBoxEvent;

typedef struct {
    MusicBoxCommand items[MUSIC_BOX_QUEUE_CAPACITY];
    atomic_uint read_index;
    atomic_uint write_index;
} MusicBoxCommandQueue;

typedef struct {
    MusicBoxEvent items[MUSIC_BOX_QUEUE_CAPACITY];
    atomic_uint read_index;
    atomic_uint write_index;
} MusicBoxEventQueue;

void music_box_command_queue_init(MusicBoxCommandQueue *queue);
bool music_box_command_queue_push(MusicBoxCommandQueue *queue,
                                  const MusicBoxCommand *command);
bool music_box_command_queue_pop(MusicBoxCommandQueue *queue,
                                 MusicBoxCommand *command);

void music_box_event_queue_init(MusicBoxEventQueue *queue);
bool music_box_event_queue_push(MusicBoxEventQueue *queue,
                                const MusicBoxEvent *event);
bool music_box_event_queue_pop(MusicBoxEventQueue *queue,
                               MusicBoxEvent *event);

#endif
