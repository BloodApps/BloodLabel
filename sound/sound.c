// Speakers and microphones for sound.blood.
//
// Linux talks to the sound server through libpulse, which PulseAudio and PipeWire (pipewire-pulse)
// both serve. The library is opened at run time and the few types are declared here, so building
// needs no development package and a computer without sound gets an error instead of not starting.
// Windows and macOS only answer "not supported" for now.
//
// Blood may call every function from several threads, and `br_sound_stop` has to reach a thread
// that waits inside another one. Streams are therefore named by numbers that are never reused:
// a number of a closed stream is answered with CLOSED and touches no memory.

#include <stddef.h>
#include <stdint.h>

// The same numbers as `check` in sound.blood.
#define UNSUPPORTED (-1)
#define NO_SERVER (-2)
#define NO_DEVICE (-3)
#define DISCONNECTED (-4)
#define STOPPED (-5)
#define CLOSED (-6)
#define BAD_FORMAT (-7)
#define PERMISSION_DENIED (-8)
#define TOO_MANY_STREAMS (-9)
#define FAILED(pa_error) (-100 - (int64_t)(pa_error))

#ifndef __linux__

int64_t br_sound_open(int32_t direction, const uint8_t *device, size_t device_len, uint32_t rate,
                      uint32_t channels) {
    (void)direction, (void)device, (void)device_len, (void)rate, (void)channels;
    return UNSUPPORTED;
}
int64_t br_sound_write(uint64_t id, const int16_t *samples, size_t count) {
    (void)id, (void)samples, (void)count;
    return UNSUPPORTED;
}
int64_t br_sound_read(uint64_t id, int16_t *samples, size_t count) {
    (void)id, (void)samples, (void)count;
    return UNSUPPORTED;
}
int64_t br_sound_drain(uint64_t id) {
    (void)id;
    return UNSUPPORTED;
}
int64_t br_sound_waiting(uint64_t id) {
    (void)id;
    return UNSUPPORTED;
}
void br_sound_stop(uint64_t id) { (void)id; }
void br_sound_close(uint64_t id) { (void)id; }
int64_t br_sound_list(int32_t direction, uint8_t *out, size_t cap) {
    (void)direction, (void)out, (void)cap;
    return UNSUPPORTED;
}

#else

#include <dlfcn.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>

// --- The part of libpulse's interface used here (stable since PulseAudio 1.0) ---

typedef struct pa_threaded_mainloop pa_threaded_mainloop;
typedef struct pa_mainloop_api pa_mainloop_api;
typedef struct pa_context pa_context;
typedef struct pa_stream pa_stream;
typedef struct pa_operation pa_operation;
typedef struct pa_time_event pa_time_event;
typedef struct pa_channel_map pa_channel_map;
typedef uint64_t pa_usec_t;

typedef struct {
    int format;
    uint32_t rate;
    uint8_t channels;
} pa_sample_spec;

typedef struct {
    uint32_t maxlength, tlength, prebuf, minreq, fragsize;
} pa_buffer_attr;

// Only the leading fields, up to the last one read here.
typedef struct {
    const char *name;
    uint32_t index;
    const char *description;
} pa_sink_info;

typedef struct {
    const char *name;
    uint32_t index;
    const char *description;
    pa_sample_spec sample_spec;
    struct {
        uint8_t channels;
        int map[32];
    } channel_map;
    uint32_t owner_module;
    struct {
        uint8_t channels;
        uint32_t values[32];
    } volume;
    int mute;
    uint32_t monitor_of_sink;
} pa_source_info;

typedef struct {
    const char *user_name, *host_name, *server_version, *server_name;
    pa_sample_spec sample_spec;
    const char *default_sink_name, *default_source_name;
} pa_server_info;

#define PA_SAMPLE_S16LE 3
#define PA_CONTEXT_NOAUTOSPAWN 1
#define PA_CONTEXT_READY 4
#define PA_CONTEXT_FAILED 5
#define PA_CONTEXT_TERMINATED 6
#define PA_STREAM_READY 2
#define PA_STREAM_FAILED 3
#define PA_STREAM_TERMINATED 4
#define PA_STREAM_INTERPOLATE_TIMING 0x0002
#define PA_STREAM_AUTO_TIMING_UPDATE 0x0008
#define PA_STREAM_DONT_MOVE 0x0200
#define PA_STREAM_ADJUST_LATENCY 0x2000
#define PA_OPERATION_RUNNING 0
#define PA_ERR_ACCESS 1
#define PA_ERR_NOENTITY 5
#define PA_ERR_TOOLARGE 18
#define PA_INVALID_INDEX ((uint32_t)-1)

typedef void (*context_cb)(pa_context *, void *);
typedef void (*stream_cb)(pa_stream *, void *);
typedef void (*request_cb)(pa_stream *, size_t, void *);
typedef void (*success_cb)(pa_stream *, int, void *);
typedef void (*time_cb)(pa_mainloop_api *, pa_time_event *, const void *, void *);
typedef void (*server_cb)(pa_context *, const pa_server_info *, void *);
typedef void (*sink_cb)(pa_context *, const pa_sink_info *, int, void *);
typedef void (*source_cb)(pa_context *, const pa_source_info *, int, void *);

#define SYMBOLS(X)                                                                                 \
    X(pa_threaded_mainloop *, pa_threaded_mainloop_new, (void))                                    \
    X(void, pa_threaded_mainloop_free, (pa_threaded_mainloop *))                                   \
    X(int, pa_threaded_mainloop_start, (pa_threaded_mainloop *))                                   \
    X(void, pa_threaded_mainloop_stop, (pa_threaded_mainloop *))                                   \
    X(void, pa_threaded_mainloop_lock, (pa_threaded_mainloop *))                                   \
    X(void, pa_threaded_mainloop_unlock, (pa_threaded_mainloop *))                                 \
    X(void, pa_threaded_mainloop_wait, (pa_threaded_mainloop *))                                   \
    X(void, pa_threaded_mainloop_signal, (pa_threaded_mainloop *, int))                            \
    X(pa_mainloop_api *, pa_threaded_mainloop_get_api, (pa_threaded_mainloop *))                   \
    X(pa_context *, pa_context_new, (pa_mainloop_api *, const char *))                             \
    X(void, pa_context_unref, (pa_context *))                                                      \
    X(int, pa_context_connect, (pa_context *, const char *, int, const void *))                    \
    X(void, pa_context_disconnect, (pa_context *))                                                 \
    X(void, pa_context_set_state_callback, (pa_context *, context_cb, void *))                     \
    X(int, pa_context_get_state, (const pa_context *))                                             \
    X(int, pa_context_errno, (const pa_context *))                                                 \
    X(pa_time_event *, pa_context_rttime_new, (const pa_context *, pa_usec_t, time_cb, void *))    \
    X(pa_usec_t, pa_rtclock_now, (void))                                                           \
    X(pa_operation *, pa_context_get_server_info, (pa_context *, server_cb, void *))               \
    X(pa_operation *, pa_context_get_sink_info_list, (pa_context *, sink_cb, void *))              \
    X(pa_operation *, pa_context_get_source_info_list, (pa_context *, source_cb, void *))          \
    X(pa_operation *, pa_context_get_sink_info_by_name,                                            \
      (pa_context *, const char *, sink_cb, void *))                                               \
    X(pa_operation *, pa_context_get_source_info_by_name,                                          \
      (pa_context *, const char *, source_cb, void *))                                             \
    X(pa_stream *, pa_stream_new,                                                                  \
      (pa_context *, const char *, const pa_sample_spec *, const pa_channel_map *))                \
    X(void, pa_stream_unref, (pa_stream *))                                                        \
    X(int, pa_stream_connect_playback,                                                             \
      (pa_stream *, const char *, const pa_buffer_attr *, int, const void *, pa_stream *))         \
    X(int, pa_stream_connect_record, (pa_stream *, const char *, const pa_buffer_attr *, int))     \
    X(int, pa_stream_disconnect, (pa_stream *))                                                    \
    X(void, pa_stream_set_state_callback, (pa_stream *, stream_cb, void *))                        \
    X(void, pa_stream_set_write_callback, (pa_stream *, request_cb, void *))                       \
    X(void, pa_stream_set_read_callback, (pa_stream *, request_cb, void *))                        \
    X(void, pa_stream_set_moved_callback, (pa_stream *, stream_cb, void *))                        \
    X(int, pa_stream_get_state, (const pa_stream *))                                               \
    X(const char *, pa_stream_get_device_name, (const pa_stream *))                                \
    X(size_t, pa_stream_writable_size, (const pa_stream *))                                        \
    X(int, pa_stream_get_latency, (pa_stream *, pa_usec_t *, int *))                               \
    X(int, pa_stream_write,                                                                        \
      (pa_stream *, const void *, size_t, void (*)(void *), int64_t, int))                         \
    X(int, pa_stream_peek, (pa_stream *, const void **, size_t *))                                 \
    X(int, pa_stream_drop, (pa_stream *))                                                          \
    X(pa_operation *, pa_stream_drain, (pa_stream *, success_cb, void *))                          \
    X(pa_operation *, pa_stream_flush, (pa_stream *, success_cb, void *))                          \
    X(pa_operation *, pa_stream_cork, (pa_stream *, int, success_cb, void *))                      \
    X(int, pa_operation_get_state, (const pa_operation *))                                         \
    X(void, pa_operation_cancel, (pa_operation *))                                                 \
    X(void, pa_operation_unref, (pa_operation *))

#define DECLARE(ret, name, args) static ret(*name) args;
SYMBOLS(DECLARE)

static int loaded;

static void load_library(void) {
    void *library = dlopen("libpulse.so.0", RTLD_NOW | RTLD_LOCAL);
    if (!library) return;
    int complete = 1;
#define LOAD(ret, name, args)                                                                      \
    *(void **)(&name) = dlsym(library, #name);                                                     \
    if (!name) complete = 0;
    SYMBOLS(LOAD)
    loaded = complete;
}

static int have_library(void) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, load_library);
    return loaded;
}

// --- A connection to the server, with its own thread ---

typedef struct {
    pa_threaded_mainloop *loop;
    pa_context *context;
    pa_stream *stream; // NULL for a connection that only lists devices
    int timed_out;     // the server did not answer in time
    int dead;          // the server or the device is gone
    int stopped;       // br_sound_stop was called
    int recording;
    int default_device;
    size_t frame;      // bytes of one sample for every channel
    uint32_t rate;
    uint64_t written;  // frames handed over since the stream opened
    size_t read_offset; // how much of the current recorded fragment was taken
    int draining;       // a drain is under way: the server takes one at a time
    int drain_failed;
} Connection;

static void wake(Connection *c) { pa_threaded_mainloop_signal(c->loop, 0); }

static void on_context_state(pa_context *context, void *userdata) {
    Connection *c = userdata;
    int state = pa_context_get_state(context);
    if (state == PA_CONTEXT_FAILED || state == PA_CONTEXT_TERMINATED) c->dead = 1;
    wake(c);
}

static void on_timeout(pa_mainloop_api *api, pa_time_event *event, const void *when, void *userdata) {
    (void)api, (void)event, (void)when;
    Connection *c = userdata;
    c->timed_out = 1;
    wake(c);
}

// Frees everything. The caller must not hold the lock.
static void disconnect(Connection *c) {
    if (c->loop) {
        pa_threaded_mainloop_lock(c->loop);
        if (c->stream) {
            pa_stream_set_state_callback(c->stream, NULL, NULL);
            pa_stream_set_write_callback(c->stream, NULL, NULL);
            pa_stream_set_read_callback(c->stream, NULL, NULL);
            pa_stream_set_moved_callback(c->stream, NULL, NULL);
            pa_stream_disconnect(c->stream);
            pa_stream_unref(c->stream);
        }
        if (c->context) {
            pa_context_set_state_callback(c->context, NULL, NULL);
            pa_context_disconnect(c->context);
            pa_context_unref(c->context);
        }
        pa_threaded_mainloop_unlock(c->loop);
        pa_threaded_mainloop_stop(c->loop);
        pa_threaded_mainloop_free(c->loop);
    }
    free(c);
}

// Returns with the lock held on success. A server that does not answer within 5 seconds counts as
// none, and so does the rest of the set-up that follows.
static int64_t connect_server(Connection **out) {
    if (!have_library()) return NO_SERVER;
    Connection *c = calloc(1, sizeof *c);
    if (!c) return FAILED(0);
    c->loop = pa_threaded_mainloop_new();
    if (!c->loop) {
        free(c);
        return FAILED(0);
    }
    c->context = pa_context_new(pa_threaded_mainloop_get_api(c->loop), "BloodLabel");
    int64_t result = NO_SERVER;
    if (!c->context) goto failed;
    pa_context_set_state_callback(c->context, on_context_state, c);
    pa_threaded_mainloop_lock(c->loop);
    if (pa_context_connect(c->context, NULL, PA_CONTEXT_NOAUTOSPAWN, NULL) < 0 ||
        pa_threaded_mainloop_start(c->loop) < 0) {
        pa_threaded_mainloop_unlock(c->loop);
        goto failed;
    }
    pa_context_rttime_new(c->context, pa_rtclock_now() + 5000000, on_timeout, c);
    while (pa_context_get_state(c->context) != PA_CONTEXT_READY) {
        if (c->dead || c->timed_out) {
            if (pa_context_errno(c->context) == PA_ERR_ACCESS) result = PERMISSION_DENIED;
            pa_threaded_mainloop_unlock(c->loop);
            goto failed;
        }
        pa_threaded_mainloop_wait(c->loop);
    }
    *out = c;
    return 0;
failed:
    disconnect(c);
    return result;
}

// --- The streams that are open ---

// Below the 64 connections that a PulseAudio server takes, which would look like no server.
#define SLOTS 32

static struct {
    uint64_t id; // 0: not open
    Connection *connection;
    int users; // calls inside this stream right now
    int taken; // from before `br_sound_open` connects until `br_sound_close` is done with it
} streams[SLOTS];
static uint64_t next_number = 1;
static pthread_mutex_t table = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t left = PTHREAD_COND_INITIALIZER;

// A free place for a new stream, or -1.
static int take_slot(void) {
    int slot = -1;
    pthread_mutex_lock(&table);
    for (int i = 0; i < SLOTS && slot < 0; i++) {
        if (!streams[i].taken) {
            streams[i].taken = 1;
            slot = i;
        }
    }
    pthread_mutex_unlock(&table);
    return slot;
}

static void free_slot(int slot) {
    pthread_mutex_lock(&table);
    streams[slot].taken = 0;
    pthread_mutex_unlock(&table);
}

static int64_t publish(int slot, Connection *c) {
    pthread_mutex_lock(&table);
    uint64_t id = next_number++ * SLOTS + (uint64_t)slot;
    streams[slot].id = id;
    streams[slot].connection = c;
    pthread_mutex_unlock(&table);
    return (int64_t)id;
}

static Connection *enter(uint64_t id) {
    Connection *c = NULL;
    pthread_mutex_lock(&table);
    if (id != 0 && streams[id % SLOTS].id == id) {
        streams[id % SLOTS].users++;
        c = streams[id % SLOTS].connection;
    }
    pthread_mutex_unlock(&table);
    return c;
}

static void leave(uint64_t id) {
    pthread_mutex_lock(&table);
    streams[id % SLOTS].users--;
    pthread_cond_broadcast(&left);
    pthread_mutex_unlock(&table);
}

// --- Streams ---

static void on_stream_state(pa_stream *stream, void *userdata) {
    Connection *c = userdata;
    int state = pa_stream_get_state(stream);
    if (state == PA_STREAM_FAILED || state == PA_STREAM_TERMINATED) c->dead = 1;
    wake(c);
}

static void on_request(pa_stream *stream, size_t bytes, void *userdata) {
    (void)stream, (void)bytes;
    wake(userdata);
}

// A monitor repeats what a speaker plays. It is not a microphone, though a server without one
// uses it as its default input.
static int is_monitor(const char *name) {
    size_t length = name ? strlen(name) : 0;
    return length >= 8 && strcmp(name + length - 8, ".monitor") == 0;
}

// The server moved a default recording, for example because the microphone was unplugged.
static void on_moved(pa_stream *stream, void *userdata) {
    Connection *c = userdata;
    if (c->recording && c->default_device && is_monitor(pa_stream_get_device_name(stream))) {
        c->dead = 1;
    }
    wake(c);
}

// With the lock held: waits for the answer to a question about the server's devices.
static int64_t finish(Connection *c, pa_operation *operation) {
    if (!operation) return DISCONNECTED;
    while (pa_operation_get_state(operation) == PA_OPERATION_RUNNING && !c->dead && !c->timed_out) {
        pa_threaded_mainloop_wait(c->loop);
    }
    // The callback gets a local of the caller: it must not run after this returns.
    int running = pa_operation_get_state(operation) == PA_OPERATION_RUNNING;
    if (running) pa_operation_cancel(operation);
    pa_operation_unref(operation);
    return running || c->dead ? DISCONNECTED : 0;
}

typedef struct {
    Connection *connection;
    int found;
} Search;

static void on_found_sink(pa_context *context, const pa_sink_info *info, int eol, void *userdata) {
    (void)context;
    Search *search = userdata;
    if (!eol && info) search->found = 1;
    wake(search->connection);
}

static void on_found_source(pa_context *context, const pa_source_info *info, int eol,
                            void *userdata) {
    (void)context;
    Search *search = userdata;
    if (!eol && info) search->found = 1;
    wake(search->connection);
}

// With the lock held. Servers disagree on what a stream for a missing device gets, so ask first.
static int64_t find(Connection *c, const char *device) {
    Search search = {c, 0};
    int64_t result = finish(c, c->recording ? pa_context_get_source_info_by_name(
                                                  c->context, device, on_found_source, &search)
                                            : pa_context_get_sink_info_by_name(
                                                  c->context, device, on_found_sink, &search));
    if (result < 0) return NO_SERVER;
    return search.found ? 0 : NO_DEVICE;
}

// With the lock held.
static int64_t start_stream(Connection *c, const char *device, uint32_t rate, uint32_t channels) {
    pa_sample_spec spec = {PA_SAMPLE_S16LE, rate, (uint8_t)channels};
    c->frame = 2 * (size_t)channels;
    c->rate = rate;
    c->stream = pa_stream_new(c->context, c->recording ? "record" : "playback", &spec, NULL);
    if (!c->stream) return BAD_FORMAT;
    pa_stream_set_state_callback(c->stream, on_stream_state, c);
    pa_stream_set_moved_callback(c->stream, on_moved, c);

    // A device the user chose is never swapped for another one behind their back.
    int flags = PA_STREAM_ADJUST_LATENCY | (c->default_device ? 0 : PA_STREAM_DONT_MOVE);
    // Playback keeps 100 ms in the server and starts once 5 ms are there, also after it ran dry,
    // so that a short sound is heard without `drain`. Recording hands over sound every 20 ms.
    pa_buffer_attr attr = {(uint32_t)-1, (uint32_t)-1, (uint32_t)-1, (uint32_t)-1, (uint32_t)-1};
    int started;
    if (c->recording) {
        attr.fragsize = (uint32_t)(rate / 50 * c->frame);
        pa_stream_set_read_callback(c->stream, on_request, c);
        started = pa_stream_connect_record(c->stream, device, &attr, flags);
    } else {
        attr.tlength = (uint32_t)(rate / 10 * c->frame);
        attr.prebuf = (uint32_t)(rate / 200 * c->frame);
        // Both keep the answer of `br_sound_waiting` up to date without asking the server again.
        flags |= PA_STREAM_INTERPOLATE_TIMING | PA_STREAM_AUTO_TIMING_UPDATE;
        pa_stream_set_write_callback(c->stream, on_request, c);
        started = pa_stream_connect_playback(c->stream, device, &attr, flags, NULL, NULL);
    }
    while (started >= 0 && pa_stream_get_state(c->stream) != PA_STREAM_READY) {
        if (c->dead || c->timed_out) break;
        pa_threaded_mainloop_wait(c->loop);
    }
    if (c->timed_out && pa_stream_get_state(c->stream) != PA_STREAM_READY) return NO_SERVER;
    if (started < 0 || c->dead) {
        // NOENTITY: unplugged since `find`, or no default device at all.
        int error = pa_context_errno(c->context);
        if (error == PA_ERR_NOENTITY) return NO_DEVICE;
        if (error == PA_ERR_ACCESS) return PERMISSION_DENIED;
        // The server has its own limit of streams on one device.
        if (error == PA_ERR_TOOLARGE) return TOO_MANY_STREAMS;
        return FAILED(error);
    }
    if (c->recording && c->default_device && is_monitor(pa_stream_get_device_name(c->stream))) {
        return NO_DEVICE;
    }
    return 0;
}

int64_t br_sound_open(int32_t direction, const uint8_t *device, size_t device_len, uint32_t rate,
                      uint32_t channels) {
    if (rate < 1000 || rate > 192000 || channels < 1 || channels > 2) return BAD_FORMAT;
    char name[512];
    if (device_len >= sizeof name) return NO_DEVICE;
    if (device_len) memcpy(name, device, device_len);
    name[device_len] = 0;

    int slot = take_slot();
    if (slot < 0) return TOO_MANY_STREAMS;
    Connection *c;
    int64_t result = connect_server(&c);
    if (result == 0) {
        c->recording = direction == 1;
        c->default_device = device_len == 0;
        result = c->default_device ? 0 : find(c, name);
        if (result == 0) result = start_stream(c, c->default_device ? NULL : name, rate, channels);
        pa_threaded_mainloop_unlock(c->loop);
        if (result < 0) disconnect(c);
    }
    if (result < 0) {
        free_slot(slot);
        return result;
    }
    return publish(slot, c);
}

// With the lock held: why the stream cannot go on, or 0.
static int64_t ended(const Connection *c) {
    if (c->stopped) return STOPPED;
    if (c->dead) return DISCONNECTED;
    return 0;
}

int64_t br_sound_write(uint64_t id, const int16_t *samples, size_t count) {
    Connection *c = enter(id);
    if (!c) return CLOSED;
    const uint8_t *data = (const uint8_t *)samples;
    size_t left_over = count * 2;
    int64_t result = 0;
    pa_threaded_mainloop_lock(c->loop);
    if (c->recording || left_over % c->frame != 0) result = BAD_FORMAT;
    while (result == 0 && (result = ended(c)) == 0 && left_over > 0) {
        size_t room = pa_stream_writable_size(c->stream);
        if (room == (size_t)-1) {
            result = DISCONNECTED;
        } else if (room < c->frame) {
            pa_threaded_mainloop_wait(c->loop);
        } else {
            size_t part = room < left_over ? room - room % c->frame : left_over;
            if (pa_stream_write(c->stream, data, part, NULL, 0, 0) < 0) result = DISCONNECTED;
            c->written += part / c->frame;
            data += part;
            left_over -= part;
        }
    }
    pa_threaded_mainloop_unlock(c->loop);
    leave(id);
    return result;
}

// Frames that were written and not heard yet. Never waits for the server.
int64_t br_sound_waiting(uint64_t id) {
    Connection *c = enter(id);
    if (!c) return CLOSED;
    pa_threaded_mainloop_lock(c->loop);
    int64_t result = c->recording ? BAD_FORMAT : ended(c);
    if (result == 0) {
        pa_usec_t time = 0;
        int negative = 0;
        // Until the server has told its timing, count a full buffer of 100 ms.
        uint64_t frames = c->rate / 10;
        if (pa_stream_get_latency(c->stream, &time, &negative) == 0) {
            if (time > 60000000) time = 60000000;
            frames = negative ? 0 : time * c->rate / 1000000;
        }
        result = (int64_t)(frames < c->written ? frames : c->written);
    }
    pa_threaded_mainloop_unlock(c->loop);
    leave(id);
    return result;
}

int64_t br_sound_read(uint64_t id, int16_t *samples, size_t count) {
    Connection *c = enter(id);
    if (!c) return CLOSED;
    uint8_t *out = (uint8_t *)samples;
    size_t wanted = count * 2, got = 0;
    int64_t result = 0;
    pa_threaded_mainloop_lock(c->loop);
    if (!c->recording || wanted % c->frame != 0) result = BAD_FORMAT;
    while (result == 0 && (result = ended(c)) == 0 && got < wanted) {
        const void *fragment = NULL;
        size_t size = 0;
        if (pa_stream_peek(c->stream, &fragment, &size) < 0) {
            c->dead = 1;
            result = DISCONNECTED;
        } else if (size == 0) {
            pa_threaded_mainloop_wait(c->loop);
        } else {
            size_t part = size - c->read_offset;
            if (part > wanted - got) part = wanted - got;
            // No data with a size is a gap in the recording: silence.
            if (fragment) memcpy(out + got, (const uint8_t *)fragment + c->read_offset, part);
            else memset(out + got, 0, part);
            got += part;
            c->read_offset += part;
            if (c->read_offset == size) {
                pa_stream_drop(c->stream);
                c->read_offset = 0;
            }
        }
    }
    // What was heard before `stop` or the end of the device belongs to the caller. The next call
    // says why the stream ended.
    if ((result == STOPPED || result == DISCONNECTED) && got > 0) result = 0;
    pa_threaded_mainloop_unlock(c->loop);
    leave(id);
    return result < 0 ? result : (int64_t)(got / 2);
}

static void on_drained(pa_stream *stream, int success, void *userdata) {
    (void)stream;
    Connection *c = userdata;
    // Not a sign that the device is gone: the stream's own state tells that.
    if (!success) c->drain_failed = 1;
    wake(c);
}

// With the lock held.
static int64_t drain(Connection *c) {
    int64_t result;
    while ((result = ended(c)) == 0 && c->draining) pa_threaded_mainloop_wait(c->loop);
    if (result < 0) return result;
    pa_operation *operation = pa_stream_drain(c->stream, on_drained, c);
    if (!operation) return FAILED(pa_context_errno(c->context));
    c->draining = 1;
    c->drain_failed = 0;
    while ((result = ended(c)) == 0 && pa_operation_get_state(operation) == PA_OPERATION_RUNNING) {
        pa_threaded_mainloop_wait(c->loop);
    }
    if (pa_operation_get_state(operation) == PA_OPERATION_RUNNING) pa_operation_cancel(operation);
    pa_operation_unref(operation);
    if (result == 0 && c->drain_failed) result = FAILED(pa_context_errno(c->context));
    c->draining = 0;
    wake(c); // the next one in line
    return result;
}

int64_t br_sound_drain(uint64_t id) {
    Connection *c = enter(id);
    if (!c) return CLOSED;
    pa_threaded_mainloop_lock(c->loop);
    int64_t result = c->recording ? BAD_FORMAT : drain(c);
    pa_threaded_mainloop_unlock(c->loop);
    leave(id);
    return result;
}

// Sends the requests and does not wait for answers, so a frozen server cannot delay it.
static void stop(Connection *c) {
    pa_threaded_mainloop_lock(c->loop);
    if (!c->stopped) {
        c->stopped = 1;
        if (!c->dead) {
            pa_operation *op;
            if ((op = pa_stream_cork(c->stream, 1, NULL, NULL))) pa_operation_unref(op);
            if ((op = pa_stream_flush(c->stream, NULL, NULL))) pa_operation_unref(op);
            pa_stream_disconnect(c->stream);
        }
        wake(c);
    }
    pa_threaded_mainloop_unlock(c->loop);
}

void br_sound_stop(uint64_t id) {
    Connection *c = enter(id);
    if (!c) return;
    stop(c);
    leave(id);
}

void br_sound_close(uint64_t id) {
    pthread_mutex_lock(&table);
    if (id == 0 || streams[id % SLOTS].id != id) {
        pthread_mutex_unlock(&table);
        return;
    }
    Connection *c = streams[id % SLOTS].connection;
    streams[id % SLOTS].id = 0; // no new calls from here on
    pthread_mutex_unlock(&table);

    stop(c);
    pthread_mutex_lock(&table);
    while (streams[id % SLOTS].users > 0) pthread_cond_wait(&left, &table);
    pthread_mutex_unlock(&table);
    disconnect(c);
    free_slot((int)(id % SLOTS));
}

// --- The list of devices ---

typedef struct {
    Connection *connection;
    int inputs;
    char default_name[512];
    uint8_t *out;
    size_t cap, length;
} List;

static void append(List *list, const char *text, char end) {
    // Tabs and line ends would break the list apart.
    for (; text && *text; text++, list->length++) {
        if (list->length < list->cap) list->out[list->length] = (uint8_t)*text < 32 ? ' ' : (uint8_t)*text;
    }
    if (list->length < list->cap) list->out[list->length] = (uint8_t)end;
    list->length++;
}

static void add_device(List *list, const char *name, const char *description) {
    append(list, name, '\t');
    append(list, description ? description : name, '\t');
    append(list, strcmp(name, list->default_name) == 0 ? "1" : "0", '\n');
}

static void on_server(pa_context *context, const pa_server_info *info, void *userdata) {
    (void)context;
    List *list = userdata;
    const char *name = NULL;
    if (info) name = list->inputs ? info->default_source_name : info->default_sink_name;
    if (name) strncpy(list->default_name, name, sizeof list->default_name - 1);
    wake(list->connection);
}

static void on_sink(pa_context *context, const pa_sink_info *info, int eol, void *userdata) {
    (void)context;
    List *list = userdata;
    if (!eol && info) add_device(list, info->name, info->description);
    wake(list->connection);
}

static void on_source(pa_context *context, const pa_source_info *info, int eol, void *userdata) {
    (void)context;
    List *list = userdata;
    if (!eol && info && info->monitor_of_sink == PA_INVALID_INDEX) {
        add_device(list, info->name, info->description);
    }
    wake(list->connection);
}

// Writes one line for each device and returns the length of all lines, which may exceed `cap`.
int64_t br_sound_list(int32_t direction, uint8_t *out, size_t cap) {
    Connection *c;
    int64_t result = connect_server(&c);
    if (result < 0) return result;
    List list = {.connection = c, .inputs = direction == 1, .out = out, .cap = cap};
    result = finish(c, pa_context_get_server_info(c->context, on_server, &list));
    if (result == 0) {
        result = finish(c, list.inputs
                               ? pa_context_get_source_info_list(c->context, on_source, &list)
                               : pa_context_get_sink_info_list(c->context, on_sink, &list));
    }
    pa_threaded_mainloop_unlock(c->loop);
    disconnect(c);
    return result < 0 ? result : (int64_t)list.length;
}

#endif
