// SPDX-License-Identifier: MIT
#include "archive.h"
#include <errno.h>
#include <spawn.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>
extern char **environ;
static bool convert(const char *script, const char *source, const char *directory)
{
    pid_t child;
    char *const args[] = {"python3", (char *)script, (char *)source, (char *)directory, NULL};
    if (posix_spawnp(&child, "python3", NULL, NULL, args, environ) != 0) return false;
    int status;
    pid_t result;
    do { result = waitpid(child, &status, 0); } while (result < 0 && errno == EINTR);
    return result == child && WIFEXITED(status) && WEXITSTATUS(status) == 0;
}
static void *archive_worker(void *argument)
{
    MusicBoxArchiveJob *job = argument;
    bool ok = mkdir(job->directory, 0755) == 0 || errno == EEXIST;
    char staging[160];
    int count = snprintf(staging, sizeof(staging), "%s/.pending-XXXXXX", job->directory);
    ok = ok && count > 0 && (size_t)count < sizeof(staging) && mkdtemp(staging) != NULL;
    if (!ok) fprintf(stderr, "Cannot prepare archive staging in %s: %s\n", job->directory, strerror(errno));
    if (ok) {
        MusicBoxSessionStore store = {.enabled = true, .sample_rate = job->sample_rate};
        if (strlen(staging) >= sizeof(store.directory)) ok = false;
        else memcpy(store.directory, staging, strlen(staging) + 1u);
        for (uint8_t slot = 0u; slot < MUSIC_BOX_LOOP_COUNT; ++slot) {
            if ((job->mask & (1u << slot)) == 0u) continue;
            const MusicBoxLoopSlot *sample = &job->samples->slots[slot];
            if (sample->trim_end <= sample->trim_start || sample->trim_end > sample->recorded_frames) {
                ok = false;
                continue;
            }
            /* Export only the retained range, without modifying the live slot. */
            MusicBoxLoopBank view = {0};
            view.slots[slot].left = sample->left + sample->trim_start;
            view.slots[slot].right = sample->right + sample->trim_start;
            view.slots[slot].recorded_frames = sample->trim_end - sample->trim_start;
            char binary[192], wav[192], temporary[196];
            (void)snprintf(binary, sizeof(binary), "%s/sample-%02u.bin", staging, (unsigned int)slot + 1u);
            (void)snprintf(wav, sizeof(wav), "%s/sample-%02u.wav", staging, (unsigned int)slot + 1u);
            (void)snprintf(temporary, sizeof(temporary), "%s.tmp", binary);
            const bool saved = strlen(staging) < sizeof(store.directory) &&
                music_box_session_store_save_sample(&store, &view, slot) &&
                convert(job->script, binary, job->directory);
            if (!saved) {
                fprintf(stderr, "Could not archive sample %u in %s\n", (unsigned int)slot + 1u, job->directory);
                ok = false;
            }
            (void)unlink(binary);
            (void)unlink(wav);
            (void)unlink(temporary);
        }
        (void)rmdir(staging);
    }
    job->success = ok;
    atomic_store_explicit(&job->done, true, memory_order_release);
    return NULL;
}
bool music_box_archive_start(MusicBoxArchiveJob *job, const MusicBoxConfig *config,
    const MusicBoxLoopBank *samples, uint32_t sample_rate, uint16_t mask)
{
    if (job->running || mask == 0u) return false;
    job->samples = samples;
    job->sample_rate = sample_rate;
    job->mask = mask;
    memcpy(job->directory, config->archive_directory, sizeof(job->directory));
    memcpy(job->script, config->archive_script, sizeof(job->script));
    atomic_init(&job->done, false);
    if (pthread_create(&job->thread, NULL, archive_worker, job) != 0) return false;
    job->running = true;
    return true;
}
void music_box_archive_join(MusicBoxArchiveJob *job)
{
    if (!job->running) return;
    (void)pthread_join(job->thread, NULL);
    job->running = false;
}
