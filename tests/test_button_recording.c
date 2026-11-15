// SPDX-License-Identifier: MIT
#include "../src/audio_engine.c"
#include <assert.h>
static void send(MusicBoxAudioEngine *e, MusicBoxCommandType type, uint8_t source)
{
    MusicBoxCommand c = {.type = type, .recording_source = source};
    assert(music_box_command_queue_push(e->commands, &c));
    process_commands(e);
}
int main(void)
{
    MusicBoxAudioEngine e = {0};
    MusicBoxCommandQueue commands;
    MusicBoxEventQueue events;
    music_box_command_queue_init(&commands);
    music_box_event_queue_init(&events);
    e.commands = &commands; e.events = &events;
    e.button_recording_slot = UINT8_MAX;
    atomic_init(&e.persistence_busy, false);
    atomic_init(&e.archive_busy, false);
    assert(music_box_transport_init(&e.transport, 100, 120000, 4));
    assert(music_box_loop_bank_init(&e.sampler_bank, 100, 1,
        MUSIC_BOX_QUANTIZE_OFF, MUSIC_BOX_MODE_SAMPLER, 0, &events));
    assert(music_box_loop_bank_init(&e.loop_bank, 100, 1,
        MUSIC_BOX_QUANTIZE_BAR, MUSIC_BOX_MODE_LOOP, 0, &events));
    /* Recording works in every mode; a source change cannot alter a live take. */
    for (uint8_t mode = 0; mode < MUSIC_BOX_MODE_COUNT; ++mode) {
        e.mode = (MusicBoxMode)mode;
        const uint8_t source = mode % 2u;
        send(&e, MUSIC_BOX_COMMAND_RECORD_BUTTON_PRESS, source);
        assert(e.button_recording_slot == mode);
        assert(e.sampler_bank.slots[mode].recorded_frames == 0);
        send(&e, MUSIC_BOX_COMMAND_SET_RECORDING_SOURCE, (uint8_t)(1u - source));
        assert(e.recording_source == (MusicBoxRecordingSource)source);
        for (unsigned int frame = 0; frame < 10; ++frame)
            music_box_loop_bank_record_sample(&e.sampler_bank, 0.25f, -0.25f);
        set_mode(&e, MUSIC_BOX_MODE_MELODY);
        atomic_store(&e.persistence_busy, true);
        send(&e, MUSIC_BOX_COMMAND_RECORD_BUTTON_RELEASE, source);
        atomic_store(&e.persistence_busy, false);
        assert(e.button_recording_slot == UINT8_MAX && e.selected_sample == mode);
        assert(e.sampler_bank.slots[mode].recorded_frames == 10);
        assert(e.sampler_bank.slots[mode].state == MUSIC_BOX_LOOP_STOPPED);
    }
    /* A long sampler press can only replay; it cannot replace stored audio. */
    e.mode = MUSIC_BOX_MODE_SAMPLER;
    MusicBoxCommand pad = {.type = MUSIC_BOX_COMMAND_PAD_PRESS, .slot = 0};
    route_pad_command(&e, &pad);
    pad.type = MUSIC_BOX_COMMAND_PAD_HOLD; route_pad_command(&e, &pad);
    pad.type = MUSIC_BOX_COMMAND_PAD_RELEASE; route_pad_command(&e, &pad);
    assert(e.sampler_bank.slots[0].recorded_frames == 10);
    assert(e.sampler_bank.slots[0].left[0] == 0.25f);
    assert(e.sampler_bank.slots[0].state == MUSIC_BOX_LOOP_ONE_SHOT);
    pad.slot = 15; pad.type = MUSIC_BOX_COMMAND_PAD_PRESS; route_pad_command(&e, &pad);
    pad.type = MUSIC_BOX_COMMAND_PAD_HOLD; route_pad_command(&e, &pad);
    assert(e.sampler_bank.slots[15].state == MUSIC_BOX_LOOP_EMPTY);
    /* An empty press/release produces a cancellation, not a stuck REC badge. */
    send(&e, MUSIC_BOX_COMMAND_RECORD_BUTTON_PRESS, 0);
    send(&e, MUSIC_BOX_COMMAND_RECORD_BUTTON_RELEASE, 0);
    assert(e.sampler_bank.slots[6].state == MUSIC_BOX_LOOP_EMPTY);
    bool cancelled = false; MusicBoxEvent event;
    while (music_box_event_queue_pop(&events, &event))
        if (event.type == MUSIC_BOX_EVENT_RECORD_CANCELLED) cancelled = true;
    assert(cancelled);
    /* Limit closes once, held button doesn't start another take on release. */
    send(&e, MUSIC_BOX_COMMAND_RECORD_BUTTON_PRESS, 1);
    for (unsigned int frame = 0; frame < 101; ++frame)
        music_box_loop_bank_record_sample(&e.sampler_bank, 0.1f, 0.1f);
    select_completed_button_recording(&e);
    assert(e.button_recording_slot == UINT8_MAX);
    assert(e.sampler_bank.slots[6].recorded_frames == 100);
    send(&e, MUSIC_BOX_COMMAND_RECORD_BUTTON_RELEASE, 1);
    assert(e.sampler_bank.slots[7].state == MUSIC_BOX_LOOP_EMPTY);
    /* Fill every remaining slot; next press cannot replace any of them. */
    for (unsigned int slot = 7; slot < 16; ++slot) {
        send(&e, MUSIC_BOX_COMMAND_RECORD_BUTTON_PRESS, 0);
        music_box_loop_bank_record_sample(&e.sampler_bank, 0.2f, 0.2f);
        send(&e, MUSIC_BOX_COMMAND_RECORD_BUTTON_RELEASE, 0);
    }
    send(&e, MUSIC_BOX_COMMAND_RECORD_BUTTON_PRESS, 0);
    assert(e.button_recording_slot == UINT8_MAX);
    bool full = false;
    while (music_box_event_queue_pop(&events, &event))
        if (event.type == MUSIC_BOX_EVENT_SAMPLE_BANK_FULL) full = true;
    assert(full && e.sampler_bank.slots[0].left[0] == 0.25f);
    music_box_loop_bank_destroy(&e.sampler_bank);
    music_box_loop_bank_destroy(&e.loop_bank);
    puts("GPIO recording lifecycle and safe sampler tests passed");
}
