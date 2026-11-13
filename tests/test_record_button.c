// SPDX-License-Identifier: MIT
#include "record_button.h"
#include <assert.h>
#include <stdio.h>
int main(void)
{
    MusicBoxRecordButton b = {.fd = -1, .debounce_ms = 20};
    music_box_record_button_sample(&b, true, 0);
    music_box_record_button_sample(&b, true, 100);
    assert(!b.pressed); /* held at boot */
    music_box_record_button_sample(&b, false, 101);
    music_box_record_button_sample(&b, false, 121);
    assert(b.armed && !b.pressed);
    music_box_record_button_sample(&b, true, 130);
    music_box_record_button_sample(&b, false, 135);
    music_box_record_button_sample(&b, true, 140);
    music_box_record_button_sample(&b, true, 159);
    assert(!b.pressed);
    music_box_record_button_sample(&b, true, 160);
    assert(b.pressed);
    music_box_record_button_sample(&b, false, 170);
    music_box_record_button_sample(&b, true, 175);
    assert(b.pressed);
    music_box_record_button_sample(&b, false, 180);
    music_box_record_button_sample(&b, false, 200);
    assert(!b.pressed);
    b.fd = 999999; b.pressed = true;
    music_box_record_button_poll(&b, 201);
    assert(b.fd == -1 && !b.pressed); /* device failure closes the take */
    MusicBoxConfig config = {.record_button_enabled = false};
    assert(music_box_record_button_open(&b, &config));
    assert(b.fd == -1);
    puts("record button debounce and failure tests passed");
}
