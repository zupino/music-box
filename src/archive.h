// SPDX-License-Identifier: MIT
#ifndef MUSIC_BOX_ARCHIVE_H
#define MUSIC_BOX_ARCHIVE_H
#include "session_store.h"
#include <pthread.h>
#include <stdatomic.h>
typedef struct {
    pthread_t thread;
    bool running, success;
    atomic_bool done;
    const MusicBoxLoopBank *samples;
    uint16_t mask;
    uint32_t sample_rate;
    char directory[MUSIC_BOX_NAME_LENGTH];
    char script[MUSIC_BOX_NAME_LENGTH];
} MusicBoxArchiveJob;
/* Caller keeps recording/deletion/trim writes blocked until join completes. */
bool music_box_archive_start(MusicBoxArchiveJob *job, const MusicBoxConfig *config,
    const MusicBoxLoopBank *samples, uint32_t sample_rate, uint16_t mask);
void music_box_archive_join(MusicBoxArchiveJob *job);
#endif
