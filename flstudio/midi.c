// Two ports of the ALSA sequencer for midi.blood.
//
// libasound is opened at run time and the few types are declared here, so building needs no
// development package, and a computer without it gets an error instead of not starting.
//
// Blood may call every function from several threads. Clients are therefore named by numbers that
// are never reused: the number of a closed client is answered with CLOSED and touches no memory.

#include <stddef.h>
#include <stdint.h>

// The same numbers as `check_midi` in midi.blood.
#define NO_LIBRARY (-1)
#define NO_SEQUENCER (-2)
#define TOO_LONG (-3)
#define FULL (-4)
#define CLOSED (-5)
#define FAILED(error) (-100 - (int64_t)(error))

// The queue of a client has 200 cells of 28 bytes, so two of these fit and larger ones get lost.
#define MAX_SENT 2048
// Longer ones are not from us. Pieces are joined up to this length.
#define MAX_HEARD 4096

#ifndef __linux__

int64_t bl_midi_open(void) { return NO_LIBRARY; }
int64_t bl_midi_send(uint64_t id, const uint8_t *message, size_t length) {
    (void)id, (void)message;
    return length > MAX_SENT ? TOO_LONG : CLOSED;
}
int64_t bl_midi_receive(uint64_t id, uint32_t wait_ms, uint8_t *out, size_t cap, uint32_t *from) {
    (void)id, (void)wait_ms, (void)out, (void)cap, (void)from;
    return CLOSED;
}
int64_t bl_midi_listeners(uint64_t id) {
    (void)id;
    return CLOSED;
}
int64_t bl_midi_connect(uint64_t a, uint64_t b) {
    (void)a, (void)b;
    return CLOSED;
}
void bl_midi_close(uint64_t id) { (void)id; }

#else

#include <dlfcn.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <pthread.h>
#include <stdlib.h>
#include <string.h>
#include <sys/eventfd.h>
#include <time.h>
#include <unistd.h>

// --- The part of libasound's interface used here ---

typedef struct snd_seq snd_seq_t;
typedef struct snd_seq_port_info snd_seq_port_info_t;

typedef struct {
    uint8_t client, port;
} Address;

typedef struct {
    uint8_t type, flags, tag, queue;
    uint32_t time[2];
    Address source, dest;
    union {
        struct __attribute__((packed)) {
            uint32_t length;
            void *data;
        } ext;
        uint8_t raw[12];
    } data;
} Event;
_Static_assert(sizeof(Event) == 28, "the size of snd_seq_event_t");

typedef void (*error_handler)(const char *file, int line, const char *function, int err,
                              const char *format, ...);

#define OPEN_DUPLEX 3
#define NONBLOCK 1
#define CAN_READ (1 << 0 | 1 << 5)  // read, and subscribe for reading
#define CAN_WRITE (1 << 1 | 1 << 6) // the same for writing
#define PORT_TYPE (1 << 1 | 1 << 20) // MIDI, made by a program
#define EVENT_SYSEX 130
#define VARIABLE_LENGTH (1 << 2)
#define QUEUE_DIRECT 253
#define TO_SUBSCRIBERS 254
#define ANY_PORT 253

#define SYMBOLS(X)                                                                                 \
    X(int, snd_seq_open, (snd_seq_t **, const char *, int, int))                                   \
    X(int, snd_seq_close, (snd_seq_t *))                                                           \
    X(int, snd_seq_client_id, (snd_seq_t *))                                                       \
    X(int, snd_seq_set_client_name, (snd_seq_t *, const char *))                                   \
    X(int, snd_seq_create_simple_port, (snd_seq_t *, const char *, unsigned, unsigned))            \
    X(int, snd_seq_connect_to, (snd_seq_t *, int, int, int))                                       \
    X(int, snd_seq_event_output_direct, (snd_seq_t *, Event *))                                    \
    X(int, snd_seq_event_input, (snd_seq_t *, Event **))                                           \
    X(int, snd_seq_poll_descriptors, (snd_seq_t *, struct pollfd *, unsigned, short))              \
    X(int, snd_seq_port_info_malloc, (snd_seq_port_info_t **))                                     \
    X(void, snd_seq_port_info_free, (snd_seq_port_info_t *))                                       \
    X(int, snd_seq_get_port_info, (snd_seq_t *, int, snd_seq_port_info_t *))                       \
    X(int, snd_seq_port_info_get_read_use, (const snd_seq_port_info_t *))                          \
    X(int, snd_lib_error_set_handler, (error_handler))

#define DECLARE(ret, name, args) static ret(*name) args;
SYMBOLS(DECLARE)

static int loaded;

// By default libasound prints to the terminal, for example that there is no sequencer.
static void say_nothing(const char *file, int line, const char *function, int err,
                        const char *format, ...) {
    (void)file, (void)line, (void)function, (void)err, (void)format;
}

static void load_library(void) {
    void *library = dlopen("libasound.so.2", RTLD_NOW | RTLD_LOCAL);
    if (!library) return;
    int complete = 1;
#define LOAD(ret, name, args)                                                                      \
    *(void **)(&name) = dlsym(library, #name);                                                     \
    if (!name) complete = 0;
    SYMBOLS(LOAD)
    if (complete) snd_lib_error_set_handler(say_nothing);
    loaded = complete;
}

static int have_library(void) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, load_library);
    return loaded;
}

// --- The clients that are open ---

typedef struct {
    snd_seq_t *seq;
    int to_fl, from_fl;       // our ports
    struct pollfd wait[2];    // the sequencer, and `close`
    pthread_mutex_t sending;  // libasound uses one buffer for all that is sent
    pthread_mutex_t receiving; // guards the fields below, too
    uint8_t part[MAX_HEARD];  // a message that has begun and not ended
    size_t part_length;       // 0: none
    uint32_t part_from;
} Client;

#define SLOTS 8

static struct {
    uint64_t id; // 0: not open
    Client *client;
    int users; // calls inside this client right now
    int taken; // until `bl_midi_close` is done with it
} clients[SLOTS];
static uint64_t next_number = 1;
static pthread_mutex_t table = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t left = PTHREAD_COND_INITIALIZER;

static Client *enter(uint64_t id) {
    Client *c = NULL;
    pthread_mutex_lock(&table);
    if (id != 0 && clients[id % SLOTS].id == id) {
        clients[id % SLOTS].users++;
        c = clients[id % SLOTS].client;
    }
    pthread_mutex_unlock(&table);
    return c;
}

static void leave(uint64_t id) {
    pthread_mutex_lock(&table);
    clients[id % SLOTS].users--;
    pthread_cond_broadcast(&left);
    pthread_mutex_unlock(&table);
}

static void free_client(Client *c) {
    if (c->wait[1].fd >= 0) close(c->wait[1].fd);
    if (c->seq) snd_seq_close(c->seq);
    pthread_mutex_destroy(&c->sending);
    pthread_mutex_destroy(&c->receiving);
    free(c);
}

static int64_t set_up(Client *c) {
    if (snd_seq_open(&c->seq, "default", OPEN_DUPLEX, NONBLOCK) < 0) {
        c->seq = NULL;
        return NO_SEQUENCER;
    }
    int error = snd_seq_set_client_name(c->seq, "BloodLabel");
    if (error < 0) return FAILED(-error);
    // The names say what each port is to the user, who sees them in FL Studio's settings.
    c->to_fl = snd_seq_create_simple_port(c->seq, "to FL", CAN_READ, PORT_TYPE);
    if (c->to_fl < 0) return FAILED(-c->to_fl);
    c->from_fl = snd_seq_create_simple_port(c->seq, "from FL", CAN_WRITE, PORT_TYPE);
    if (c->from_fl < 0) return FAILED(-c->from_fl);
    if (snd_seq_poll_descriptors(c->seq, &c->wait[0], 1, POLLIN) != 1) return FAILED(EIO);
    c->wait[1].fd = eventfd(0, EFD_CLOEXEC | EFD_NONBLOCK);
    c->wait[1].events = POLLIN;
    if (c->wait[1].fd < 0) return FAILED(errno);
    // Programs that BloodLabel starts must not keep the ports open.
    fcntl(c->wait[0].fd, F_SETFD, FD_CLOEXEC);
    return 0;
}

int64_t bl_midi_open(void) {
    if (!have_library()) return NO_LIBRARY;
    int slot = -1;
    pthread_mutex_lock(&table);
    for (int i = 0; i < SLOTS && slot < 0; i++) {
        if (!clients[i].taken) {
            clients[i].taken = 1;
            slot = i;
        }
    }
    pthread_mutex_unlock(&table);
    if (slot < 0) return FAILED(EMFILE);

    int64_t result = FAILED(ENOMEM);
    Client *c = calloc(1, sizeof *c);
    if (c) {
        c->wait[1].fd = -1;
        pthread_mutex_init(&c->sending, NULL);
        pthread_mutex_init(&c->receiving, NULL);
        result = set_up(c);
        if (result < 0) free_client(c);
    }
    pthread_mutex_lock(&table);
    if (result < 0) {
        clients[slot].taken = 0;
    } else {
        result = (int64_t)(next_number++ * SLOTS + (uint64_t)slot);
        clients[slot].id = (uint64_t)result;
        clients[slot].client = c;
    }
    pthread_mutex_unlock(&table);
    return result;
}

void bl_midi_close(uint64_t id) {
    pthread_mutex_lock(&table);
    if (id == 0 || clients[id % SLOTS].id != id) {
        pthread_mutex_unlock(&table);
        return;
    }
    Client *c = clients[id % SLOTS].client;
    clients[id % SLOTS].id = 0; // no new calls from here on
    eventfd_write(c->wait[1].fd, 1);
    while (clients[id % SLOTS].users > 0) pthread_cond_wait(&left, &table);
    pthread_mutex_unlock(&table);
    free_client(c);
    pthread_mutex_lock(&table);
    clients[id % SLOTS].taken = 0;
    pthread_mutex_unlock(&table);
}

// --- Messages ---

int64_t bl_midi_send(uint64_t id, const uint8_t *message, size_t length) {
    if (length > MAX_SENT) return TOO_LONG;
    Client *c = enter(id);
    if (!c) return CLOSED;
    Event event;
    memset(&event, 0, sizeof event);
    event.type = EVENT_SYSEX;
    event.flags = VARIABLE_LENGTH;
    event.queue = QUEUE_DIRECT;
    event.source.port = (uint8_t)c->to_fl;
    event.dest.client = TO_SUBSCRIBERS;
    event.dest.port = ANY_PORT;
    event.data.ext.length = (uint32_t)length;
    event.data.ext.data = (void *)message;
    pthread_mutex_lock(&c->sending);
    int result = snd_seq_event_output_direct(c->seq, &event);
    pthread_mutex_unlock(&c->sending);
    leave(id);
    if (result == -ENOMEM || result == -EAGAIN) return FULL;
    return result < 0 ? FAILED(-result) : 0;
}

static int64_t now_ms(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

// Takes one piece. Returns the length of the message in `out` when it is whole, otherwise 0.
static size_t take(Client *c, const Event *event, uint8_t *out) {
    const uint8_t *piece = event->data.ext.data;
    size_t length = event->data.ext.length;
    uint32_t from = (uint32_t)event->source.client << 8 | event->source.port;
    if (length == 0) return 0;
    int starts = piece[0] == 0xF0, ends = piece[length - 1] == 0xF7;
    if (starts && ends) {
        // Another sender's message does not disturb one that is still arriving in pieces.
        if (from == c->part_from) c->part_length = 0;
        if (length > MAX_HEARD) return 0;
        memcpy(out, piece, length);
        return length;
    }
    if (starts) {
        c->part_length = 0;
        c->part_from = from;
    } else if (c->part_length == 0 || from != c->part_from) {
        return 0;
    }
    if (c->part_length + length > MAX_HEARD) {
        c->part_length = 0;
        return 0;
    }
    memcpy(c->part + c->part_length, piece, length);
    c->part_length += length;
    if (!ends) return 0;
    length = c->part_length;
    memcpy(out, c->part, length);
    c->part_length = 0;
    return length;
}

static int64_t receive(Client *c, uint32_t wait_ms, uint8_t *out, uint32_t *from) {
    int64_t end = now_ms() + wait_ms;
    // At most 200 events wait in the queue. After them the time counts, also when more keep coming.
    for (int taken = 0;; taken++) {
        if (taken > 200 && now_ms() >= end) return 0;
        Event *event = NULL;
        int result = snd_seq_event_input(c->seq, &event);
        if (result >= 0 && event) {
            if (event->type != EVENT_SYSEX) continue;
            size_t length = take(c, event, out);
            if (length == 0) continue;
            *from = (uint32_t)event->source.client << 8 | event->source.port;
            return (int64_t)length;
        }
        if (result == -ENOSPC) {
            // The queue was full and the system emptied it, so the rest of a piece is gone, too.
            c->part_length = 0;
            continue;
        }
        if (result < 0 && result != -EAGAIN && result != -EINTR) return FAILED(-result);
        int64_t rest = end - now_ms();
        if (rest < 0) rest = 0;
        int ready = poll(c->wait, 2, rest > 60000 ? 60000 : (int)rest);
        if (ready < 0 && errno != EINTR) return FAILED(errno);
        if (ready > 0 && c->wait[1].revents) return CLOSED;
        if (ready > 0 && c->wait[0].revents & (POLLERR | POLLHUP | POLLNVAL)) return FAILED(EIO);
        if (ready == 0 && now_ms() >= end) return 0;
    }
}

int64_t bl_midi_receive(uint64_t id, uint32_t wait_ms, uint8_t *out, size_t cap, uint32_t *from) {
    if (cap < MAX_HEARD) return FAILED(EINVAL);
    Client *c = enter(id);
    if (!c) return CLOSED;
    pthread_mutex_lock(&c->receiving);
    int64_t result = receive(c, wait_ms, out, from);
    pthread_mutex_unlock(&c->receiving);
    leave(id);
    return result;
}

int64_t bl_midi_listeners(uint64_t id) {
    Client *c = enter(id);
    if (!c) return CLOSED;
    snd_seq_port_info_t *info = NULL;
    int result = snd_seq_port_info_malloc(&info);
    if (result >= 0) {
        result = snd_seq_get_port_info(c->seq, c->to_fl, info);
        if (result >= 0) result = snd_seq_port_info_get_read_use(info);
        snd_seq_port_info_free(info);
    }
    leave(id);
    return result < 0 ? FAILED(-result) : result;
}

int64_t bl_midi_connect(uint64_t a, uint64_t b) {
    Client *first = enter(a);
    if (!first) return CLOSED;
    Client *second = enter(b);
    if (!second) {
        leave(a);
        return CLOSED;
    }
    int result = snd_seq_connect_to(first->seq, first->to_fl, snd_seq_client_id(second->seq),
                                    second->from_fl);
    if (result >= 0) {
        result = snd_seq_connect_to(second->seq, second->to_fl, snd_seq_client_id(first->seq),
                                    first->from_fl);
    }
    leave(a);
    leave(b);
    return result < 0 ? FAILED(-result) : 0;
}

#endif
