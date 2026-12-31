// Decodes OGG Vorbis and Opus files with libvorbisfile and libopusfile.
//
// Both libraries are opened at run time and the few types of their stable interfaces are declared
// here, so building needs no development package, the app starts without them, and they are kept
// up to date by the system. Of libvorbisfile only the calls to open and read are used.
//
// Every call works on the whole file in memory and keeps nothing, so several songs may be decoded
// at once.

#include <stddef.h>
#include <stdint.h>
#include <string.h>

// The same numbers as `check_ogg` in ogg.blood.
#define NO_LIBRARY (-1)
#define BAD_FILE (-2)
#define FORMAT_CHANGE (-3)

#define KIND_VORBIS 0
#define KIND_OPUS 1

#ifndef __linux__

int64_t br_ogg_open(int32_t kind, const uint8_t *data, size_t len, uint32_t *rate, size_t rates) {
    (void)kind, (void)data, (void)len, (void)rate, (void)rates;
    return NO_LIBRARY;
}
int64_t br_ogg_read(int32_t kind, const uint8_t *data, size_t len, int16_t *out, size_t count) {
    (void)kind, (void)data, (void)len, (void)out, (void)count;
    return NO_LIBRARY;
}

#else

#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>

// libvorbisfile. `OggVorbis_File` is under 1 KiB on 64 bits; this is room to spare.
typedef struct {
    _Alignas(16) unsigned char opaque[8192];
} VorbisFile;

typedef struct {
    size_t (*read)(void *, size_t, size_t, void *);
    int (*seek)(void *, int64_t, int);
    int (*close)(void *);
    long (*tell)(void *);
} VorbisCallbacks;

// The first fields of `vorbis_info`.
typedef struct {
    int version;
    int channels;
    long rate;
} VorbisInfo;

static struct {
    int (*open)(void *, VorbisFile *, const char *, long, VorbisCallbacks);
    VorbisInfo *(*info)(VorbisFile *, int);
    int64_t (*total)(VorbisFile *, int);
    long (*read)(VorbisFile *, char *, int, int, int, int, int *);
    int (*clear)(VorbisFile *);
} vorbis;

static struct {
    void *(*open)(const unsigned char *, size_t, int *);
    int64_t (*total)(const void *, int);
    int (*read_stereo)(void *, int16_t *, int);
    void (*free)(void *);
} opus;

#define HOLE (-3)

static pthread_once_t once = PTHREAD_ONCE_INIT;
static int have_vorbis, have_opus;

static void load(void) {
    void *v = dlopen("libvorbisfile.so.3", RTLD_NOW | RTLD_LOCAL);
    if (v) {
        *(void **)&vorbis.open = dlsym(v, "ov_open_callbacks");
        *(void **)&vorbis.info = dlsym(v, "ov_info");
        *(void **)&vorbis.total = dlsym(v, "ov_pcm_total");
        *(void **)&vorbis.read = dlsym(v, "ov_read");
        *(void **)&vorbis.clear = dlsym(v, "ov_clear");
        have_vorbis = vorbis.open && vorbis.info && vorbis.total && vorbis.read && vorbis.clear;
    }
    void *o = dlopen("libopusfile.so.0", RTLD_NOW | RTLD_LOCAL);
    if (o) {
        *(void **)&opus.open = dlsym(o, "op_open_memory");
        *(void **)&opus.total = dlsym(o, "op_pcm_total");
        *(void **)&opus.read_stereo = dlsym(o, "op_read_stereo");
        *(void **)&opus.free = dlsym(o, "op_free");
        have_opus = opus.open && opus.total && opus.read_stereo && opus.free;
    }
}

typedef struct {
    const uint8_t *data;
    size_t len;
    size_t at;
} Memory;

static size_t memory_read(void *out, size_t size, size_t count, void *source) {
    Memory *m = source;
    if (size == 0) return 0;
    size_t left = (m->len - m->at) / size;
    if (count > left) count = left;
    memcpy(out, m->data + m->at, count * size);
    m->at += count * size;
    return count;
}

static int memory_seek(void *source, int64_t offset, int whence) {
    Memory *m = source;
    int64_t base = whence == SEEK_SET ? 0 : whence == SEEK_CUR ? (int64_t)m->at : (int64_t)m->len;
    if (offset < -base || offset > (int64_t)m->len - base) return -1;
    m->at = (size_t)(base + offset);
    return 0;
}

static long memory_tell(void *source) { return (long)((Memory *)source)->at; }

// Opens the file. `memory` has to live as long as `file`.
static int vorbis_start(VorbisFile *file, Memory *memory) {
    VorbisCallbacks calls = {memory_read, memory_seek, NULL, memory_tell};
    return vorbis.open(memory, file, NULL, 0, calls);
}

// Frames of the whole file, and the frames a second in `rate[0]`.
int64_t br_ogg_open(int32_t kind, const uint8_t *data, size_t len, uint32_t *rate, size_t rates) {
    pthread_once(&once, load);
    if (rates < 1) return BAD_FILE;
    if (kind == KIND_OPUS) {
        if (!have_opus) return NO_LIBRARY;
        int error = 0;
        void *file = opus.open(data, len, &error);
        if (!file) return BAD_FILE;
        int64_t total = opus.total(file, -1);
        opus.free(file);
        // Opus is always heard at this rate.
        rate[0] = 48000;
        return total < 0 ? BAD_FILE : total;
    }
    if (!have_vorbis) return NO_LIBRARY;
    Memory memory = {data, len, 0};
    VorbisFile file;
    if (vorbis_start(&file, &memory) != 0) return BAD_FILE;
    int64_t total = vorbis.total(&file, -1);
    VorbisInfo *info = vorbis.info(&file, -1);
    long hertz = info ? info->rate : 0;
    vorbis.clear(&file);
    if (total < 0 || hertz <= 0 || hertz > 1000000) return BAD_FILE;
    rate[0] = (uint32_t)hertz;
    return total;
}

static int64_t opus_frames(const uint8_t *data, size_t len, int16_t *out, size_t frames) {
    int error = 0;
    void *file = opus.open(data, len, &error);
    if (!file) return BAD_FILE;
    size_t done = 0;
    int64_t result = 0;
    while (done < frames) {
        size_t room = frames - done;
        // 120 ms, the longest packet, so that no call has too little room to go on.
        int16_t piece[2 * 5760];
        int got = opus.read_stereo(file, piece, 2 * 5760);
        if (got == HOLE) continue;
        if (got < 0) result = BAD_FILE;
        if (got <= 0) break;
        size_t keep = (size_t)got < room ? (size_t)got : room;
        memcpy(out + 2 * done, piece, keep * 2 * sizeof *out);
        done += keep;
    }
    opus.free(file);
    return result < 0 ? result : (int64_t)done;
}

static int64_t vorbis_frames(const uint8_t *data, size_t len, int16_t *out, size_t frames) {
    Memory memory = {data, len, 0};
    VorbisFile file;
    if (vorbis_start(&file, &memory) != 0) return BAD_FILE;
    size_t done = 0;
    int64_t result = 0;
    int channels = 0;
    long hertz = 0;
    while (done < frames) {
        char piece[4096];
        int stream = 0;
        // 16 bit, signed, little-endian.
        long got = vorbis.read(&file, piece, sizeof piece, 0, 2, 1, &stream);
        if (got == HOLE) continue;
        if (got < 0) result = BAD_FILE;
        if (got <= 0) break;
        // Files joined to each other may differ.
        VorbisInfo *info = vorbis.info(&file, -1);
        if (!info || info->channels < 1) {
            result = BAD_FILE;
            break;
        }
        if (channels == 0) {
            channels = info->channels;
            hertz = info->rate;
        } else if (channels != info->channels || hertz != info->rate) {
            result = FORMAT_CHANGE;
            break;
        }
        size_t width = 2 * (size_t)channels;
        for (size_t at = 0; at + width <= (size_t)got && done < frames; at += width, done++) {
            // A mono file sounds on both sides, of more than two channels the first two are kept.
            memcpy(&out[2 * done], piece + at, 2);
            memcpy(&out[2 * done + 1], piece + at + (channels > 1 ? 2 : 0), 2);
        }
    }
    vorbis.clear(&file);
    return result < 0 ? result : (int64_t)done;
}

// Writes up to `count / 2` frames to `out`, left and right alternating, and returns how many.
int64_t br_ogg_read(int32_t kind, const uint8_t *data, size_t len, int16_t *out, size_t count) {
    pthread_once(&once, load);
    if (kind == KIND_OPUS) return have_opus ? opus_frames(data, len, out, count / 2) : NO_LIBRARY;
    return have_vorbis ? vorbis_frames(data, len, out, count / 2) : NO_LIBRARY;
}

#endif
