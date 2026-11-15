// SPDX-License-Identifier: MIT
#include "../src/audio_engine.c"
#include "archive.h"
#include <assert.h>
#include <dirent.h>
#include <sys/stat.h>
#include <unistd.h>
static void gesture(MusicBoxAudioEngine *e, MusicBoxCommandType type, uint8_t slot)
{
    MusicBoxCommand c = {.type = type, .slot = slot};
    route_pad_command(e, &c);
}
static bool event_value(MusicBoxEventQueue *events, MusicBoxEventType type, uint64_t value)
{
    MusicBoxEvent event; bool found = false;
    while (music_box_event_queue_pop(events, &event))
        if (event.type == type && event.value == value) found = true;
    return found;
}
static void populate(MusicBoxAudioEngine *e)
{
    for (uint8_t slot = 0; slot < 3; ++slot) {
        MusicBoxLoopSlot *s = &e->sampler_bank.slots[slot];
        s->recorded_frames = 5; s->trim_start = 1; s->trim_end = 4;
        s->state = MUSIC_BOX_LOOP_STOPPED;
        for (unsigned int i = 0; i < 5; ++i) { s->left[i] = (float)i / 10.0f; s->right[i] = -(float)i / 10.0f; }
    }
}
int main(void)
{
    MusicBoxAudioEngine e = {0};
    MusicBoxCommandQueue commands; MusicBoxEventQueue events;
    music_box_command_queue_init(&commands); music_box_event_queue_init(&events);
    e.commands = &commands; e.events = &events; e.button_recording_slot = UINT8_MAX;
    atomic_init(&e.persistence_busy, false); atomic_init(&e.archive_busy, false);
    assert(music_box_transport_init(&e.transport, 100, 120000, 4));
    assert(music_box_loop_bank_init(&e.sampler_bank, 100, 1, MUSIC_BOX_QUANTIZE_OFF,
        MUSIC_BOX_MODE_SAMPLER, 0, &events));
    assert(music_box_loop_bank_init(&e.loop_bank, 100, 1, MUSIC_BOX_QUANTIZE_BAR,
        MUSIC_BOX_MODE_LOOP, 0, &events));
    populate(&e); e.mode = MUSIC_BOX_MODE_FILES;
    gesture(&e, MUSIC_BOX_COMMAND_PAD_PRESS, 2);
    assert(e.files_prompt && e.files_target == 2 && e.sampler_bank.slots[2].recorded_frames == 5);
    gesture(&e, MUSIC_BOX_COMMAND_PAD_PRESS, 3); /* cannot confirm before origin release */
    assert(e.files_prompt && e.sampler_bank.slots[2].recorded_frames == 5);
    gesture(&e, MUSIC_BOX_COMMAND_PAD_RELEASE, 2);
    gesture(&e, MUSIC_BOX_COMMAND_PAD_PRESS, 4); /* second row, left side: store */
    assert(!e.files_prompt && atomic_load(&e.archive_busy));
    assert(event_value(&events, MUSIC_BOX_EVENT_ARCHIVE_REQUEST, 4u));
    assert(e.sampler_bank.slots[2].recorded_frames == 5);
    gesture(&e, MUSIC_BOX_COMMAND_PAD_HOLD, 4); /* confirmation hold cannot open ALL */
    assert(!e.files_prompt);
    atomic_store(&e.archive_busy, false);
    gesture(&e, MUSIC_BOX_COMMAND_PAD_PRESS, 1);
    gesture(&e, MUSIC_BOX_COMMAND_PAD_RELEASE, 1);
    gesture(&e, MUSIC_BOX_COMMAND_PAD_PRESS, 15); /* any right column: delete target */
    assert(e.sampler_bank.slots[1].recorded_frames == 0 && e.sampler_bank.slots[0].recorded_frames == 5);
    populate(&e);
    gesture(&e, MUSIC_BOX_COMMAND_PAD_PRESS, 0);
    gesture(&e, MUSIC_BOX_COMMAND_PAD_HOLD, 0);
    assert(e.files_target == UINT8_MAX && e.sampler_bank.slots[0].recorded_frames == 5);
    gesture(&e, MUSIC_BOX_COMMAND_PAD_RELEASE, 0);
    gesture(&e, MUSIC_BOX_COMMAND_PAD_PRESS, 13); /* left side stores all */
    assert(event_value(&events, MUSIC_BOX_EVENT_ARCHIVE_REQUEST, 7u));
    atomic_store(&e.archive_busy, false);
    gesture(&e, MUSIC_BOX_COMMAND_PAD_PRESS, 0);
    gesture(&e, MUSIC_BOX_COMMAND_PAD_HOLD, 0);
    gesture(&e, MUSIC_BOX_COMMAND_PAD_RELEASE, 0);
    gesture(&e, MUSIC_BOX_COMMAND_PAD_PRESS, 14);
    for (uint8_t slot = 0; slot < 3; ++slot) assert(e.sampler_bank.slots[slot].recorded_frames == 0);
    populate(&e);
    gesture(&e, MUSIC_BOX_COMMAND_PAD_PRESS, 0);
    set_mode(&e, MUSIC_BOX_MODE_SAMPLER);
    assert(!e.files_prompt);
    e.mode = MUSIC_BOX_MODE_FILES;
    gesture(&e, MUSIC_BOX_COMMAND_PAD_PRESS, 0);
    gesture(&e, MUSIC_BOX_COMMAND_PAD_RELEASE, 0);
    e.transport.frame_position = e.files_deadline;
    process_commands(&e);
    assert(!e.files_prompt && e.sampler_bank.slots[0].recorded_frames == 5);
    e.button_recording_slot = 3;
    gesture(&e, MUSIC_BOX_COMMAND_PAD_PRESS, 0);
    assert(!e.files_prompt);
    e.button_recording_slot = UINT8_MAX;
    /* Real worker and real converter: trimmed binary and stereo WAV pairs. */
    char directory[] = "/tmp/mb-archive-XXXXXX"; assert(mkdtemp(directory));
    MusicBoxConfig config; music_box_config_defaults(&config);
    (void)snprintf(config.archive_directory, sizeof(config.archive_directory), "%s", directory);
    (void)snprintf(config.archive_script, sizeof(config.archive_script), "scripts/archive-sample.py");
    MusicBoxArchiveJob job = {0};
    for (unsigned int run = 0; run < 2; ++run) {
        assert(music_box_archive_start(&job, &config, &e.sampler_bank, 100, 7u));
        music_box_archive_join(&job); assert(job.success);
    }
    DIR *dir = opendir(directory); assert(dir); struct dirent *entry;
    unsigned int binaries = 0, waves = 0;
    while ((entry = readdir(dir))) {
        if (entry->d_name[0] == '.') continue;
        char path[512]; (void)snprintf(path, sizeof(path), "%s/%s", directory, entry->d_name);
        FILE *file = fopen(path, "rb"); assert(file);
        if (strstr(entry->d_name, ".bin")) {
            struct { char magic[8]; uint32_t rate, reserved; uint64_t frames; } header;
            assert(fread(&header, sizeof(header), 1, file) == 1);
            assert(header.frames == 3 && header.rate == 100);
            float first; assert(fread(&first, sizeof(first), 1, file) == 1 && first == 0.1f);
            ++binaries;
        } else {
            unsigned char header[44]; assert(fread(header, sizeof(header), 1, file) == 1);
            assert(memcmp(header, "RIFF", 4) == 0 && memcmp(header+8, "WAVE", 4) == 0);
            assert(header[22] == 2 && header[40] == 12); /* stereo, 3 x 2 x 2 bytes */
            ++waves;
        }
        fclose(file); assert(unlink(path) == 0);
    }
    closedir(dir); assert(binaries == 6 && waves == 6);
    assert(e.sampler_bank.slots[0].recorded_frames == 5 && e.sampler_bank.slots[0].trim_start == 1);
    /* Converter failure creates no published pair, and reports failure. */
    (void)snprintf(config.archive_script, sizeof(config.archive_script), "/nonexistent/archive.py");
    assert(music_box_archive_start(&job, &config, &e.sampler_bank, 100, 1u));
    music_box_archive_join(&job); assert(!job.success);
    assert(rmdir(directory) == 0);
    music_box_loop_bank_destroy(&e.sampler_bank); music_box_loop_bank_destroy(&e.loop_bank);
    puts("Files confirmation, archive pairs, trim and failure tests passed");
}
