/* SPDX-License-Identifier: Apache-2.0 */
/*
 * tests/codecs/flac_seek_end_test.c — a FLAC seek must never look like a disk
 * failure.
 *
 * dr_flac's seek search probes past the end of the file (its first byte range
 * is the uncompressed size). Through the player's real chain — decoder over
 * read-ahead over diskbuf — that probe used to latch diskbuf's disk error, so
 * a scrub into the last part of a track stopped the queue when the track
 * ended. The backing source refuses an out-of-range seek exactly as player.c's
 * fat_src_seek does.
 */

#include "arena.h"
#include "decoder.h"
#include "diskbuf.h"
#include "flac.h"
#include "readahead.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>

static uint8_t *g_file;
static long     g_len, g_pos;

static size_t src_read(void *ud, void *buf, size_t n)
{
    (void)ud;
    size_t left = (size_t)(g_len - g_pos);
    if (n > left) n = left;
    for (size_t i = 0; i < n; i++) ((uint8_t *)buf)[i] = g_file[g_pos + (long)i];
    g_pos += (long)n;
    return n;
}
static int src_seek(void *ud, int off, int origin)
{
    (void)ud;
    long t = (origin == DECODER_SEEK_SET) ? off
           : (origin == DECODER_SEEK_END) ? g_len + off : g_pos + off;
    if (t < 0 || t > g_len) return 0;
    g_pos = t;
    return 1;
}
static int64_t src_tell(void *ud) { (void)ud; return g_pos; }
static int     src_err(void *ud)  { (void)ud; return 0; }

static uint8_t arena_mem[256 * 1024];
static uint8_t ring[8u * 1024u * 1024u];
static uint8_t ra_mem[32 * 1024];

int main(int argc, char **argv)
{
    char path[1024];
    if (argc < 2) return 2;
    snprintf(path, sizeof path, "%s/beethoven_1s_48k_s16_stereo.flac", argv[1]);
    FILE *f = fopen(path, "rb");
    if (!f) { perror(path); return 2; }
    fseek(f, 0, SEEK_END);
    g_len = ftell(f);
    rewind(f);
    g_file = malloc((size_t)g_len);
    if (!g_file || fread(g_file, 1, (size_t)g_len, f) != (size_t)g_len) return 2;
    fclose(f);

    decoder_source_t in = { .read = src_read, .seek = src_seek, .tell = src_tell };
    decoder_source_t dsrc, rsrc;
    diskbuf_t        db;
    readahead_t      ra;
    decoder_arena_t  arena;
    decoder_t        d;
    diskbuf_init(&db, &in, ring, sizeof ring, 1024u * 1024u,
                 sizeof ring - 128u * 1024u);
    diskbuf_set_error_hook(&db, src_err, NULL);
    diskbuf_as_source(&db, &dsrc);
    readahead_init(&ra, &dsrc, ra_mem, sizeof ra_mem);
    readahead_as_source(&ra, &rsrc);
    decoder_arena_init(&arena, arena_mem, sizeof arena_mem);
    decoder_alloc_t al = decoder_arena_allocator(&arena);
    if (flac_open_stream(&d, &rsrc, &al) != DECODER_OK) {
        printf("open failed\n");
        return 1;
    }

    int bad = 0;
    for (int tenth = 1; tenth <= 10; tenth++) {
        uint64_t at = d.total_frames * (uint64_t)tenth / 10u;
        if (at >= d.total_frames) at = d.total_frames - 1u;
        int sk = d.ops->seek(&d, at);
        int er = diskbuf_error(&db);
        static int16_t pcm[1024 * 2];
        uint64_t got = 0;
        for (int n; (n = d.ops->decode(&d, pcm, 1024)) > 0; ) got += (uint64_t)n;
        int ok = sk == DECODER_OK && !er && got == d.total_frames - at &&
                 !diskbuf_error(&db);
        printf("[seek to %d/10] %s\n", tenth, ok ? "PASS" : "FAIL");
        bad |= !ok;
    }
    free(g_file);
    return bad;
}
