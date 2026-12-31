// HTTP requests through the system's libcurl, one new connection for each request.
// libcurl is opened at run time and the few types and numbers are declared here: no -dev package needed.
// libcurl checks certificate and host name by itself. Nothing here changes that, and check.sh allows
// only the options below. Redirects are never followed, and nothing is ever sent twice.
// Nothing here prints, so no token and no address can reach a log.

#include <stddef.h>
#include <stdint.h>

// The same numbers as `check` in transport.blood.
#define NO_LIBRARY (-1)
#define BAD_ADDRESS (-2)
#define NOT_SENT (-3)
#define TLS (-4)
#define LOST (-5)
#define TIMED_OUT (-6)
#define STOPPED (-7)
#define CLOSED (-8)

// The same numbers as `open` in transport.blood.
#define FLAG_POST 1
#define FLAG_PLAIN 2
#define FLAG_PUT 4
#define FLAG_PATCH 8
#define FLAG_OWN_STOP 16

#ifndef __linux__

int64_t bl_http_open(uint32_t flags, const uint8_t *url, size_t url_len, const uint8_t *headers,
                     size_t headers_len, uint32_t header_count, const uint8_t *body, size_t body_len,
                     uint32_t connect_ms, uint32_t total_ms, uint32_t idle_s) {
    (void)flags, (void)url, (void)url_len, (void)headers, (void)headers_len, (void)header_count;
    (void)body, (void)body_len, (void)connect_ms, (void)total_ms, (void)idle_s;
    return NO_LIBRARY;
}
int64_t bl_http_head(uint64_t id, uint8_t *out, size_t cap) {
    (void)id, (void)out, (void)cap;
    return CLOSED;
}
int64_t bl_http_read(uint64_t id, uint8_t *out, size_t cap) {
    (void)id, (void)out, (void)cap;
    return CLOSED;
}
void bl_http_close(uint64_t id) { (void)id; }
void bl_http_stop_all(void) {}

#else

#define _GNU_SOURCE // explicit_bzero
#include <dlfcn.h>
#include <pthread.h>
#include <signal.h>
#include <stdlib.h>
#include <string.h>

#if defined(__ANDROID__)
// Android's C library has no explicit_bzero. The barrier keeps the compiler from dropping the write.
static void explicit_bzero(void *data, size_t length) {
    memset(data, 0, length);
    __asm__ __volatile__("" : : "r"(data) : "memory");
}
#endif

typedef void CURL;
typedef void CURLM;
struct curl_slist;
typedef struct {
    int msg;
    CURL *easy;
    union { void *whatever; int result; } data;
} CURLMsg;

#define GLOBAL_DEFAULT 3
#define MSG_DONE 1

#define OPT_TIMEOUT_MS 155
#define OPT_CONNECTTIMEOUT_MS 156
#define OPT_LOW_SPEED_LIMIT 19
#define OPT_LOW_SPEED_TIME 20
#define OPT_SSLVERSION 32
#define OPT_POST 47
#define OPT_FOLLOWLOCATION 52
#define OPT_HTTPGET 80
#define OPT_HTTP_VERSION 84
#define OPT_NOSIGNAL 99
#define OPT_PROTOCOLS 181
#define OPT_SUPPRESS_CONNECT_HEADERS 265
#define OPT_WRITEDATA 10001
#define OPT_URL 10002
#define OPT_USERAGENT 10018
#define OPT_HTTPHEADER 10023
#define OPT_HEADERDATA 10029
#define OPT_CUSTOMREQUEST 10036
#define OPT_COPYPOSTFIELDS 10165
#define OPT_NOPROXY 10177
#define OPT_WRITEFUNCTION 20011
#define OPT_HEADERFUNCTION 20079
#define OPT_POSTFIELDSIZE_LARGE 30120

#define PROTOCOL_HTTP 1L
#define PROTOCOL_HTTPS 2L
#define HTTP_1_1 2L
#define AT_LEAST_TLS_1_2 6L

#define SYMBOLS(X)                                                                                  \
    X(int, curl_global_init, (long))                                                                \
    X(CURL *, curl_easy_init, (void))                                                               \
    X(int, curl_easy_setopt, (CURL *, int, ...))                                                    \
    X(void, curl_easy_cleanup, (CURL *))                                                            \
    X(struct curl_slist *, curl_slist_append, (struct curl_slist *, const char *))                  \
    X(void, curl_slist_free_all, (struct curl_slist *))                                             \
    X(CURLM *, curl_multi_init, (void))                                                             \
    X(int, curl_multi_add_handle, (CURLM *, CURL *))                                                \
    X(int, curl_multi_remove_handle, (CURLM *, CURL *))                                             \
    X(int, curl_multi_cleanup, (CURLM *))                                                           \
    X(int, curl_multi_perform, (CURLM *, int *))                                                    \
    X(int, curl_multi_poll, (CURLM *, void *, unsigned, int, int *))                                \
    X(CURLMsg *, curl_multi_info_read, (CURLM *, int *))

#define DECLARE(ret, name, args) static ret(*name) args;
SYMBOLS(DECLARE)

static int loaded;

static void load_library(void) {
    void *library = dlopen("libcurl.so.4", RTLD_NOW | RTLD_LOCAL);
    if (!library) return;
    int complete = 1;
#define LOAD(ret, name, args)                                                                       \
    *(void **)(&name) = dlsym(library, #name);                                                      \
    if (!name) complete = 0;
    SYMBOLS(LOAD)
    if (!complete || curl_global_init(GLOBAL_DEFAULT) != 0) return;
    // OpenSSL writes without MSG_NOSIGNAL, so a closed connection could end the program.
    struct sigaction now;
    if (sigaction(SIGPIPE, NULL, &now) == 0 && !(now.sa_flags & SA_SIGINFO) && now.sa_handler == SIG_DFL)
        signal(SIGPIPE, SIG_IGN);
    loaded = 1;
}

// --- Bytes that may contain a token: every copy is wiped ---

typedef struct { char *data; size_t length, room, taken; } Bytes;

static int bytes_add(Bytes *b, const char *data, size_t length) {
    if (b->length + length > b->room) {
        size_t room = (b->length + length) * 2 + 1024;
        char *grown = malloc(room);
        if (!grown) return 0;
        if (b->data) {
            memcpy(grown, b->data, b->length);
            explicit_bzero(b->data, b->room);
            free(b->data);
        }
        b->data = grown;
        b->room = room;
    }
    if (length) memcpy(b->data + b->length, data, length);
    b->length += length;
    return 1;
}

static void bytes_free(Bytes *b) {
    if (b->data) explicit_bzero(b->data, b->room);
    free(b->data);
    memset(b, 0, sizeof *b);
}

static char *text_copy(const uint8_t *data, size_t length) {
    char *text = malloc(length + 1);
    if (!text) return NULL;
    if (length) memcpy(text, data, length);
    text[length] = 0;
    return text;
}

static void text_free(char *text, size_t length) {
    if (text) explicit_bzero(text, length);
    free(text);
}

// --- Requests ---

#define MAX_REQUESTS 32

typedef struct {
    uint64_t id; // 0: the place is free
    uint64_t stops_at_start;
    int busy;    // a call works on it, without holding `mutex`
    int closing;
    int own_stop; // `bl_http_stop_all` leaves it alone
    CURL *easy;
    CURLM *multi;
    struct curl_slist *headers;
    Bytes head, body;
    int head_done, done;
    int64_t result; // once `done`: 0 or an error
} Request;

static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t idle = PTHREAD_COND_INITIALIZER;
static Request requests[MAX_REQUESTS];
static uint64_t last_id;
static uint64_t stops;

static size_t on_header(char *data, size_t size, size_t count, void *arg) {
    Request *r = arg;
    size_t length = size * count;
    if (r->head_done) return length; // trailers
    if (length >= 5 && memcmp(data, "HTTP/", 5) == 0) {
        r->head.length = 0; // a new answer after an interim one, such as 100
    }
    size_t text = length;
    while (text > 0 && (data[text - 1] == '\n' || data[text - 1] == '\r')) text--;
    if (text == 0) {
        // "HTTP/1.1 1xx" is interim: the real answer follows.
        const char *space = r->head.length ? memchr(r->head.data, ' ', r->head.length) : NULL;
        size_t at = space ? (size_t)(space - r->head.data) + 1 : 0;
        if (space && at < r->head.length && r->head.data[at] != '1') r->head_done = 1;
        return length;
    }
    // More than any real server sends: end the request.
    if (r->head.length + text > 256 * 1024) return 0;
    if (!bytes_add(&r->head, data, text) || !bytes_add(&r->head, "\n", 1)) return 0;
    return length;
}

static size_t on_body(char *data, size_t size, size_t count, void *arg) {
    Request *r = arg;
    size_t length = size * count;
    return bytes_add(&r->body, data, length) ? length : 0;
}

static int64_t meaning(int result) {
    switch (result) {
    case 0: return 0;
    case 3: return BAD_ADDRESS;                   // malformed address
    case 5: case 6: case 7: return NOT_SENT;      // proxy, name, connection
    case 28: return TIMED_OUT;
    case 35: case 60: case 77: return TLS;        // handshake, certificate, CA file
    default: return LOST;                         // the server may have seen the request
    }
}

static void release(Request *r) {
    if (r->multi && r->easy) curl_multi_remove_handle(r->multi, r->easy);
    if (r->easy) curl_easy_cleanup(r->easy);
    if (r->multi) curl_multi_cleanup(r->multi);
    if (r->headers) curl_slist_free_all(r->headers);
    bytes_free(&r->head);
    bytes_free(&r->body);
    memset(r, 0, sizeof *r);
}

// The request, which nobody else uses until `give_back`. NULL if it is closed or unknown.
static Request *take(uint64_t id) {
    pthread_mutex_lock(&mutex);
    for (;;) {
        Request *r = NULL;
        for (int i = 0; id && i < MAX_REQUESTS; i++)
            if (requests[i].id == id && !requests[i].closing) r = &requests[i];
        if (!r || !r->busy) {
            if (r) r->busy = 1;
            pthread_mutex_unlock(&mutex);
            return r;
        }
        pthread_cond_wait(&idle, &mutex);
    }
}

static void give_back(Request *r) {
    pthread_mutex_lock(&mutex);
    r->busy = 0;
    pthread_cond_broadcast(&idle);
    pthread_mutex_unlock(&mutex);
}

static int is_stopped(Request *r) {
    pthread_mutex_lock(&mutex);
    int stopped = r->closing || (!r->own_stop && stops != r->stops_at_start);
    pthread_mutex_unlock(&mutex);
    return stopped;
}

// Moves bytes until there is something new: the whole head, or with `body` a piece of the body.
static int64_t advance(Request *r, int body) {
    while (!r->done && !(body ? r->body.taken < r->body.length : r->head_done)) {
        if (is_stopped(r)) return STOPPED;
        int running = 0, left = 0;
        if (curl_multi_perform(r->multi, &running) != 0) {
            r->done = 1;
            r->result = LOST;
            break;
        }
        for (CURLMsg *m; (m = curl_multi_info_read(r->multi, &left));)
            if (m->msg == MSG_DONE) {
                r->done = 1;
                r->result = meaning(m->data.result);
            }
        if (r->done || (body ? r->body.taken < r->body.length : r->head_done)) break;
        curl_multi_poll(r->multi, NULL, 0, 100, NULL);
    }
    return 0;
}

// Only this one host may be asked without encryption.
static int is_local(const char *url) {
    static const char start[] = "http://127.0.0.1:";
    if (strncmp(url, start, sizeof start - 1) != 0) return 0;
    const char *p = url + sizeof start - 1;
    size_t digits = strspn(p, "0123456789");
    return digits > 0 && digits <= 5 && p[digits] == '/';
}

static int is_clean(const char *text, size_t length) {
    for (size_t i = 0; i < length; i++)
        if ((unsigned char)text[i] < 0x20 || text[i] == 0x7f) return 0;
    return 1;
}

// Takes `lines` apart: one header in each line.
static int add_headers(Request *r, char *lines, size_t length, uint32_t count) {
    uint32_t found = 0;
    for (char *line = lines, *end = lines + length; line < end;) {
        char *stop = memchr(line, '\n', (size_t)(end - line));
        if (!stop) return 0;
        *stop = 0;
        if (!is_clean(line, (size_t)(stop - line)) || !strchr(line, ':')) return 0;
        struct curl_slist *more = curl_slist_append(r->headers, line);
        if (!more) return 0;
        r->headers = more;
        found++;
        line = stop + 1;
    }
    return found == count;
}

#define SET(option, value)                                                                          \
    if (curl_easy_setopt(r->easy, option, value) != 0) return NO_LIBRARY;

static int64_t prepare(Request *r, uint32_t flags, const char *url, const uint8_t *body, size_t body_len,
                       uint32_t connect_ms, uint32_t total_ms, uint32_t idle_s) {
    int plain = (flags & FLAG_PLAIN) != 0;
    SET(OPT_NOSIGNAL, 1L)
    SET(OPT_FOLLOWLOCATION, 0L)
    SET(OPT_PROTOCOLS, plain ? PROTOCOL_HTTP : PROTOCOL_HTTPS)
    SET(OPT_SSLVERSION, AT_LEAST_TLS_1_2)
    SET(OPT_HTTP_VERSION, HTTP_1_1)
    // Otherwise the answer of a proxy to CONNECT would look like the answer of the server.
    SET(OPT_SUPPRESS_CONNECT_HEADERS, 1L)
    if (plain) SET(OPT_NOPROXY, "*")
    SET(OPT_CONNECTTIMEOUT_MS, (long)connect_ms)
    if (total_ms) {
        SET(OPT_TIMEOUT_MS, (long)total_ms)
    } else {
        SET(OPT_LOW_SPEED_LIMIT, 1L)
        SET(OPT_LOW_SPEED_TIME, (long)idle_s)
    }
    SET(OPT_USERAGENT, "BloodLabel")
    SET(OPT_HTTPHEADER, r->headers)
    SET(OPT_HEADERFUNCTION, on_header)
    SET(OPT_HEADERDATA, r)
    SET(OPT_WRITEFUNCTION, on_body)
    SET(OPT_WRITEDATA, r)
    if (flags & (FLAG_POST | FLAG_PUT | FLAG_PATCH)) {
        SET(OPT_POST, 1L)
        SET(OPT_POSTFIELDSIZE_LARGE, (int64_t)body_len)
        SET(OPT_COPYPOSTFIELDS, body_len ? (const char *)body : "")
        // These two words and no text of a caller, so there is no way to ask for DELETE.
        if (flags & FLAG_PUT) SET(OPT_CUSTOMREQUEST, "PUT")
        if (flags & FLAG_PATCH) SET(OPT_CUSTOMREQUEST, "PATCH")
    } else {
        SET(OPT_HTTPGET, 1L)
    }
    if (curl_easy_setopt(r->easy, OPT_URL, url) != 0) return BAD_ADDRESS;
    return curl_multi_add_handle(r->multi, r->easy) == 0 ? 0 : NO_LIBRARY;
}

// Prepares a request and returns its number. `head` or `read` sends it. `headers` has one header
// in each line. `total_ms` 0: no limit, but `idle_s` seconds without a byte end it.
int64_t bl_http_open(uint32_t flags, const uint8_t *url, size_t url_len, const uint8_t *headers,
                     size_t headers_len, uint32_t header_count, const uint8_t *body, size_t body_len,
                     uint32_t connect_ms, uint32_t total_ms, uint32_t idle_s) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, load_library);
    if (!loaded) return NO_LIBRARY;
    if (url_len == 0 || memchr(url, 0, url_len) || !is_clean((const char *)url, url_len)) return BAD_ADDRESS;

    pthread_mutex_lock(&mutex);
    Request *r = NULL;
    for (int i = 0; i < MAX_REQUESTS && !r; i++)
        if (!requests[i].id) r = &requests[i];
    if (!r) {
        pthread_mutex_unlock(&mutex);
        return NOT_SENT;
    }
    r->id = ++last_id;
    r->stops_at_start = stops;
    r->own_stop = (flags & FLAG_OWN_STOP) != 0;
    r->busy = 1;
    uint64_t id = r->id;
    pthread_mutex_unlock(&mutex);

    int64_t result = NO_LIBRARY;
    char *address = text_copy(url, url_len);
    char *lines = text_copy(headers, headers_len);
    r->easy = curl_easy_init();
    r->multi = curl_multi_init();
    if (address && lines && r->easy && r->multi) {
        if ((flags & FLAG_PLAIN) ? !is_local(address) : strncmp(address, "https://", 8) != 0)
            result = BAD_ADDRESS;
        else if (!add_headers(r, lines, headers_len, header_count))
            result = BAD_ADDRESS;
        else
            result = prepare(r, flags, address, body, body_len, connect_ms, total_ms, idle_s);
    }
    text_free(address, url_len);
    text_free(lines, headers_len);

    if (result == 0) {
        give_back(r);
        return (int64_t)id;
    }
    pthread_mutex_lock(&mutex);
    release(r);
    pthread_cond_broadcast(&idle);
    pthread_mutex_unlock(&mutex);
    return result;
}

// Waits for the status line and the headers. Their length; they are copied to `out` if they fit.
int64_t bl_http_head(uint64_t id, uint8_t *out, size_t cap) {
    Request *r = take(id);
    if (!r) return CLOSED;
    int64_t result = advance(r, 0);
    if (result == 0) {
        if (r->head_done) {
            result = (int64_t)r->head.length;
            if (r->head.length <= cap) memcpy(out, r->head.data, r->head.length);
        } else {
            result = r->result ? r->result : LOST;
        }
    }
    give_back(r);
    return result;
}

// Waits for the next piece of the body. 0 is its end.
int64_t bl_http_read(uint64_t id, uint8_t *out, size_t cap) {
    Request *r = take(id);
    if (!r) return CLOSED;
    int64_t result = advance(r, 1);
    if (result == 0) {
        size_t length = r->body.length - r->body.taken;
        if (length > cap) length = cap;
        if (length > 0) {
            memcpy(out, r->body.data + r->body.taken, length);
            r->body.taken += length;
            if (r->body.taken == r->body.length) {
                explicit_bzero(r->body.data, r->body.length);
                r->body.taken = r->body.length = 0;
            }
            result = (int64_t)length;
        } else {
            result = r->result;
        }
    }
    give_back(r);
    return result;
}

// Ends and frees the request, also when another task waits in `head` or `read`.
void bl_http_close(uint64_t id) {
    pthread_mutex_lock(&mutex);
    Request *r = NULL;
    for (int i = 0; id && i < MAX_REQUESTS; i++)
        if (requests[i].id == id && !requests[i].closing) r = &requests[i];
    if (r) {
        r->closing = 1;
        while (r->busy) pthread_cond_wait(&idle, &mutex);
        release(r);
        pthread_cond_broadcast(&idle);
    }
    pthread_mutex_unlock(&mutex);
}

// Every request that is open now ends with STOPPED within about 100 ms, but not with FLAG_OWN_STOP. Later ones are not affected.
void bl_http_stop_all(void) {
    pthread_mutex_lock(&mutex);
    stops++;
    pthread_mutex_unlock(&mutex);
}

#endif
