// Reads a sound file into 16-bit samples: OGG Vorbis (stb_vorbis.c, public domain, by Sean Barrett) or WAV with 16 bits.
// SPDX-License-Identifier: GPL-3.0-only
#pragma once
#include "orbeats_helpers.h"

#pragma clang diagnostic push
#pragma clang diagnostic ignored "-Weverything"
#define STB_VORBIS_NO_STDIO
#define STB_VORBIS_NO_PUSHDATA_API
#define STB_VORBIS_MAX_CHANNELS 2
#define NDEBUG  // A damaged file must not end the game. The test tries many.
#include "stb_vorbis.c"
#undef NDEBUG
#include <assert.h>
#undef R
#undef L
#undef C
#pragma clang diagnostic pop

struct sound { int16_t *pcm; int frames, channels, rate; size_t room; };
static void *get_memory(size_t size) { void *p = NULL; return sceKernelMmap(0, size, 3, 0x1000 | 0x2, -1, 0, &p) < 0 ? NULL : p; }
static void drop_sound(struct sound *s) { if (s->pcm) sceKernelMunmap(s->pcm, s->room); *s = (struct sound){ 0 }; }
static bool room_for(struct sound *s, int64_t frames, int most_seconds) {
    if (s->rate < 8000 || s->rate > 192000 || (s->channels != 1 && s->channels != 2) || frames <= 0) return false;
    if (frames > (int64_t)s->rate * most_seconds) frames = (int64_t)s->rate * most_seconds;  // The rest is left out.
    s->frames = (int)frames, s->room = ((size_t)frames * (size_t)s->channels * 2 + 0x3FFF) & ~(size_t)0x3FFF;
    return (s->pcm = get_memory(s->room));
}

static uint32_t le(const uint8_t *p, int n) { uint32_t v = 0; for (int i = n; i--;) v = v << 8 | p[i]; return v; }
static bool decode_wav(const uint8_t *file, size_t size, int most_seconds, struct sound *s) {
    bool known = false;
    if (size < 12 || memcmp(file, "RIFF", 4) || memcmp(file + 8, "WAVE", 4)) return false;
    for (size_t at = 12; at + 8 <= size;) {
        const size_t length = le(file + at + 4, 4), room = size - at - 8, n = length < room ? length : room;
        const uint8_t *in = file + at + 8;
        if (!memcmp(file + at, "fmt ", 4) && n >= 16) {
            const uint32_t kind = le(in, 2);
            if ((kind != 1 && kind != 0xFFFE) || le(in + 14, 2) != 16) return false;
            s->channels = (int)le(in + 2, 2), s->rate = (int)le(in + 4, 4), known = true;
        } else if (!memcmp(file + at, "data", 4) && known) {
            if (s->channels < 1 || s->channels > 2 || !room_for(s, (int64_t)(n / 2 / (size_t)s->channels), most_seconds)) return false;
            memcpy(s->pcm, in, (size_t)s->frames * (size_t)s->channels * 2);
            return true;
        }
        if (length >= room) break;
        at += 8 + length + (length & 1);
    }
    return false;
}
static bool decode_ogg(const uint8_t *file, size_t size, int most_seconds, struct sound *s) {
    enum { WORK = 4 << 20 };  // More than any decoder of two channels needs.
    int error = 0, done = 0;
    stb_vorbis_alloc work = { get_memory(WORK), WORK };
    stb_vorbis *v = work.alloc_buffer && size < INT32_MAX ? stb_vorbis_open_memory(file, (int)size, &error, &work) : NULL;
    if (v) {
        const stb_vorbis_info info = stb_vorbis_get_info(v);
        s->channels = info.channels, s->rate = (int)info.sample_rate;
        if (room_for(s, stb_vorbis_stream_length_in_samples(v), most_seconds)) {
            for (int n; done < s->frames; done += n)
                if ((n = stb_vorbis_get_samples_short_interleaved(v, s->channels, s->pcm + (size_t)done * (size_t)s->channels, (s->frames - done) * s->channels)) <= 0) break;
        }
        s->frames = done;
        stb_vorbis_close(v);
    }
    if (work.alloc_buffer) sceKernelMunmap(work.alloc_buffer, WORK);
    if (!done) drop_sound(s);
    return done > 0;
}
static bool read_sound(const char *path, size_t most_bytes, int most_seconds, struct sound *s) {
    *s = (struct sound){ 0 };
    const int fd = sceKernelOpen(path, 0, 0);
    if (fd < 0) return false;
    const int64_t size = sceKernelLseek(fd, 0, 2);
    const size_t room = size > 0 ? ((size_t)size + 0x3FFF) & ~(size_t)0x3FFF : 0;
    uint8_t *file = room && (size_t)size <= most_bytes && sceKernelLseek(fd, 0, 0) == 0 ? get_memory(room) : NULL;
    size_t at = 0;
    for (int64_t n; file && at < (size_t)size && (n = sceKernelRead(fd, file + at, (size_t)size - at)) > 0; at += (size_t)n) ;
    sceKernelClose(fd);
    const bool ok = file && at == (size_t)size && (at > 4 && !memcmp(file, "OggS", 4) ? decode_ogg(file, at, most_seconds, s) : decode_wav(file, at, most_seconds, s));
    if (file) sceKernelMunmap(file, room);
    if (!ok) drop_sound(s), bs_log("cannot use %s: it has to be OGG Vorbis or WAV with 16 bits, mono or stereo, up to %d MB", path, (int)(most_bytes >> 20));
    return ok;
}
