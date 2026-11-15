// SPDX-License-Identifier: MIT
#include "../src/display.c"
#include <assert.h>
int main(void)
{
    assert(glyph_for('F')[0] == 0x7f);
    const char *labels = "FILES WAVE SIN TRI SQR SAW C Q R TAP/HOLD STORE OR DEL LEFT RIGHT ALL SAMPLES? SAVE ERROR SAVED EMPTY BUSY DELETED SAVING CHECK LOG";
    for (const char *c = labels; *c; ++c)
        if (*c != ' ') assert(glyph_for(*c) != font[0].columns);
    MusicBoxDisplay d;
    MusicBoxConfig config = {.display_enabled = false};
    assert(music_box_display_init(&d, &config));
    assert(d.mode == MUSIC_BOX_MODE_WAVE);
    d.enabled = true;
    d.mode = MUSIC_BOX_MODE_WAVE;
    d.wave_parameters[1] = 100;
    d.wave_parameters[3] = 45;
    draw_wave_screen(&d);
    uint8_t before[sizeof(d.pixels)];
    memcpy(before, d.pixels, sizeof(before));
    const uint8_t values[] = {100, 20, 127, 127};
    for (uint8_t parameter = 0; parameter < 4; ++parameter) {
        MusicBoxEvent event = {.type = MUSIC_BOX_EVENT_WAVE_PARAMETER_CHANGED,
            .bank = MUSIC_BOX_MODE_WAVE, .slot = parameter,
            .value = values[parameter]};
        music_box_display_handle_event(&d, &event);
        assert(d.dirty && d.wave_parameters[parameter] == values[parameter]);
        memset(d.pixels, 0, sizeof(d.pixels));
        draw_wave_screen(&d);
        assert(memcmp(before, d.pixels, sizeof(before)) != 0);
        memcpy(before, d.pixels, sizeof(before));
    }
    memset(d.pixels, 0, sizeof(d.pixels));
    draw_recording_source(&d);
    memcpy(before, d.pixels, sizeof(before));
    MusicBoxEvent source = {.type = MUSIC_BOX_EVENT_RECORDING_SOURCE_CHANGED,
        .bank = MUSIC_BOX_MODE_SAMPLER, .value = MUSIC_BOX_RECORD_MONITOR};
    music_box_display_handle_event(&d, &source);
    draw_recording_source(&d);
    assert(memcmp(before, d.pixels, sizeof(before)) != 0);
    d.recording_slots[MUSIC_BOX_MODE_SAMPLER] = 1;
    d.blink_on = false;
    draw_recording_source(&d);
    for (unsigned int x = 110; x < 118; ++x) assert(d.pixels[x + 3*128] == 0);
    source.type = MUSIC_BOX_EVENT_RECORD_CANCELLED;
    music_box_display_handle_event(&d, &source);
    assert(d.recording_slots[MUSIC_BOX_MODE_SAMPLER] == 0);
    source.type = MUSIC_BOX_EVENT_FILES_PROMPT;
    source.bank = MUSIC_BOX_MODE_FILES; source.slot = 2; source.value = 1;
    music_box_display_handle_event(&d, &source);
    assert(d.files_prompt && !d.files_all && d.files_slot == 2);
    memset(d.pixels, 0, sizeof(d.pixels)); draw_files_screen(&d);
    memcpy(before, d.pixels, sizeof(before));
    source.value = 2; music_box_display_handle_event(&d, &source);
    assert(d.files_all);
    memset(d.pixels, 0, sizeof(d.pixels)); draw_files_screen(&d);
    assert(memcmp(before, d.pixels, sizeof(before)) != 0);
    source.type = MUSIC_BOX_EVENT_MODE_CHANGED; source.value = MUSIC_BOX_MODE_PAD;
    music_box_display_handle_event(&d, &source);
    assert(!d.files_prompt);
    source.type = MUSIC_BOX_EVENT_ARCHIVE_REQUEST; source.value = 7;
    music_box_display_handle_event(&d, &source); assert(d.files_saving);
    source.type = MUSIC_BOX_EVENT_FILES_NOTICE; source.value = 1;
    music_box_display_handle_event(&d, &source); assert(!d.files_saving && d.files_notice == 1);
    puts("wave display, source icons and Files confirmation tests passed");
}
