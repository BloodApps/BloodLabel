// Small secrets in the Secret Service (GNOME Keyring, KWallet, KeePassXC) through libsecret.
// libsecret is opened at run time and the few types are declared here: no -dev package needed.
// No function asks to unlock: a locked keyring is the answer LOCKED. Every call ends after timeout_ms.
// Calls run one after the other. Nothing here prints, so no secret or address can reach a log.
// Do not add a prompt with a timeout: gnome-keyring 46.1 exits when a client dismisses its prompt.

#include <stddef.h>
#include <stdint.h>

// The same numbers as `check` in secrets.blood.
#define NO_LIBRARY (-1)
#define NO_BUS (-2)
#define NO_SERVICE (-3)
#define NO_KEYRING (-4)
#define LOCKED (-5)
#define NOT_FOUND (-6)
#define TIMED_OUT (-7)
#define FAILED (-8)
#define BAD_INPUT (-9)

#ifndef __linux__

int64_t bl_secret_store(const uint8_t *account, size_t account_len, const uint8_t *secret,
                        size_t secret_len, uint32_t timeout_ms) {
    (void)account, (void)account_len, (void)secret, (void)secret_len, (void)timeout_ms;
    return NO_LIBRARY;
}

int64_t bl_secret_lookup(const uint8_t *account, size_t account_len, uint8_t *out, size_t cap,
                         uint32_t timeout_ms) {
    (void)account, (void)account_len, (void)out, (void)cap, (void)timeout_ms;
    return NO_LIBRARY;
}

int64_t bl_secret_clear(const uint8_t *account, size_t account_len, uint32_t timeout_ms) {
    (void)account, (void)account_len, (void)timeout_ms;
    return NO_LIBRARY;
}

#else

#include <dlfcn.h>
#include <errno.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>

typedef struct { uint32_t domain; int code; char *message; } GError;
typedef struct GList { void *data; struct GList *next, *prev; } GList;
typedef struct GHashTable GHashTable;
typedef struct GCancellable GCancellable;
typedef struct SecretService SecretService;
typedef struct SecretCollection SecretCollection;
typedef struct SecretItem SecretItem;
typedef struct SecretValue SecretValue;

// Layout of libsecret's public SecretSchema.
typedef struct {
    const char *name;
    int flags;
    struct { const char *name; int type; } attributes[32];
    int reserved;
    void *reserved1[7];
} SecretSchema;

#define SERVICE_OPEN_SESSION (1 << 1)
#define SEARCH_ALL (1 << 1)
#define SEARCH_LOAD_SECRETS (1 << 3)
#define ITEM_CREATE_REPLACE (1 << 1)

typedef unsigned (*hash_fn)(const void *);
typedef int (*equal_fn)(const void *, const void *);

#define SYMBOLS(X)                                                                                  \
    X(GCancellable *, g_cancellable_new, (void))                                                    \
    X(void, g_cancellable_cancel, (GCancellable *))                                                 \
    X(int, g_cancellable_is_cancelled, (GCancellable *))                                            \
    X(void, g_object_unref, (void *))                                                               \
    X(void, g_error_free, (GError *))                                                               \
    X(void, g_list_free, (GList *))                                                                 \
    X(GHashTable *, g_hash_table_new, (hash_fn, equal_fn))                                          \
    X(int, g_hash_table_insert, (GHashTable *, void *, void *))                                     \
    X(void, g_hash_table_unref, (GHashTable *))                                                     \
    X(unsigned, g_str_hash, (const void *))                                                         \
    X(int, g_str_equal, (const void *, const void *))                                               \
    X(SecretService *, secret_service_get_sync, (int, GCancellable *, GError **))                   \
    X(GList *, secret_service_search_sync,                                                          \
      (SecretService *, const SecretSchema *, GHashTable *, int, GCancellable *, GError **))        \
    X(SecretCollection *, secret_collection_for_alias_sync,                                         \
      (SecretService *, const char *, int, GCancellable *, GError **))                              \
    X(int, secret_collection_get_locked, (SecretCollection *))                                      \
    X(SecretItem *, secret_item_create_sync,                                                        \
      (SecretCollection *, const SecretSchema *, GHashTable *, const char *, SecretValue *, int,    \
       GCancellable *, GError **))                                                                  \
    X(int, secret_item_get_locked, (SecretItem *))                                                  \
    X(SecretValue *, secret_item_get_secret, (SecretItem *))                                        \
    X(int, secret_item_delete_sync, (SecretItem *, GCancellable *, GError **))                      \
    X(SecretValue *, secret_value_new, (const char *, ptrdiff_t, const char *))                     \
    X(const char *, secret_value_get, (SecretValue *, size_t *))                                    \
    X(void, secret_value_unref, (void *))

#define DECLARE(ret, name, args) static ret(*name) args;
SYMBOLS(DECLARE)

static int loaded;

static void load_library(void) {
    // dlsym on this handle also finds GLib and GIO, which libsecret depends on.
    // Never closed: GLib cannot be unloaded.
    void *library = dlopen("libsecret-1.so.0", RTLD_NOW | RTLD_LOCAL);
    if (!library) return;
    int complete = 1;
#define LOAD(ret, name, args)                                                                       \
    *(void **)(&name) = dlsym(library, #name);                                                      \
    if (!name) complete = 0;
    SYMBOLS(LOAD)
    loaded = complete;
}

// Without this, GIO may start a new bus with dbus-launch when DISPLAY is set.
static int have_bus(void) {
    const char *address = getenv("DBUS_SESSION_BUS_ADDRESS");
    if (address && *address) return 1;
    const char *run = getenv("XDG_RUNTIME_DIR");
    char path[512];
    struct stat st;
    if (!run || snprintf(path, sizeof path, "%s/bus", run) >= (int)sizeof path) return 0;
    return stat(path, &st) == 0 && S_ISSOCK(st.st_mode);
}

// --- One call: a cancellable and a thread that cancels it at the deadline ---

typedef struct {
    GCancellable *cancel;
    SecretService *service;
    pthread_t watchdog;
    pthread_mutex_t mutex;
    pthread_cond_t cond;
    struct timespec deadline;
    int done;
} Call;

static void *watch(void *arg) {
    Call *c = arg;
    pthread_mutex_lock(&c->mutex);
    while (!c->done)
        if (pthread_cond_timedwait(&c->cond, &c->mutex, &c->deadline) == ETIMEDOUT) break;
    int expired = !c->done;
    pthread_mutex_unlock(&c->mutex);
    if (expired) g_cancellable_cancel(c->cancel);
    return NULL;
}

static int64_t finish(Call *c, int64_t result) {
    pthread_mutex_lock(&c->mutex);
    c->done = 1;
    pthread_cond_signal(&c->cond);
    pthread_mutex_unlock(&c->mutex);
    pthread_join(c->watchdog, NULL);
    if (result < 0 && g_cancellable_is_cancelled(c->cancel)) result = TIMED_OUT;
    if (c->service) g_object_unref(c->service);
    g_object_unref(c->cancel);
    pthread_cond_destroy(&c->cond);
    pthread_mutex_destroy(&c->mutex);
    return result;
}

static int64_t failed(GError *error, int64_t result) {
    if (error) {
        g_error_free(error);
    }
    return result;
}

static int64_t start(Call *c, uint32_t timeout_ms) {
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, load_library);
    if (!loaded) return NO_LIBRARY;
    if (!have_bus()) return NO_BUS;
    memset(c, 0, sizeof *c);
    c->cancel = g_cancellable_new();
    pthread_condattr_t attr;
    pthread_condattr_init(&attr);
    pthread_condattr_setclock(&attr, CLOCK_MONOTONIC);
    pthread_cond_init(&c->cond, &attr);
    pthread_condattr_destroy(&attr);
    pthread_mutex_init(&c->mutex, NULL);
    clock_gettime(CLOCK_MONOTONIC, &c->deadline);
    c->deadline.tv_sec += timeout_ms / 1000;
    c->deadline.tv_nsec += (long)(timeout_ms % 1000) * 1000000;
    if (c->deadline.tv_nsec >= 1000000000) c->deadline.tv_sec++, c->deadline.tv_nsec -= 1000000000;
    if (pthread_create(&c->watchdog, NULL, watch, c) != 0) {
        g_object_unref(c->cancel);
        return FAILED;
    }
    GError *error = NULL;
    c->service = secret_service_get_sync(SERVICE_OPEN_SESSION, c->cancel, &error);
    if (!c->service) return finish(c, failed(error, NO_SERVICE));
    return 0;
}

static const SecretSchema SCHEMA = {
    .name = "org.bloodapps.BloodLabel.Secret",
    .attributes = {{"account", 0}},
};

static int valid_text(const uint8_t *p, size_t n) { return n > 0 && !memchr(p, 0, n); }

static GHashTable *attributes(char *account) {
    GHashTable *table = g_hash_table_new(g_str_hash, g_str_equal);
    g_hash_table_insert(table, (void *)"account", account);
    return table;
}

static void free_items(GList *items) {
    for (GList *i = items; i; i = i->next) g_object_unref(i->data);
    g_list_free(items);
}

// Without a match, a locked keyring cannot say whether it has the secret: gnome-keyring does not
// find locked items by the name of their schema, and KeePassXC does not show a closed database.
static int64_t not_found(Call *c) {
    GError *error = NULL;
    SecretCollection *collection =
        secret_collection_for_alias_sync(c->service, "default", 0, c->cancel, &error);
    if (!collection) return failed(error, error ? FAILED : NOT_FOUND);
    int locked = secret_collection_get_locked(collection);
    g_object_unref(collection);
    return locked ? LOCKED : NOT_FOUND;
}

static int64_t store(const uint8_t *account, size_t account_len, const uint8_t *secret,
                        size_t secret_len, uint32_t timeout_ms) {
    if (!valid_text(account, account_len) || !valid_text(secret, secret_len)) return BAD_INPUT;
    Call c;
    int64_t result = start(&c, timeout_ms);
    if (result < 0) return result;
    GError *error = NULL;
    SecretCollection *collection =
        secret_collection_for_alias_sync(c.service, "default", 0, c.cancel, &error);
    if (!collection) return finish(&c, failed(error, error ? FAILED : NO_KEYRING));
    if (secret_collection_get_locked(collection)) {
        g_object_unref(collection);
        return finish(&c, LOCKED);
    }
    char *name = strndup((const char *)account, account_len);
    GHashTable *table = attributes(name);
    SecretValue *value = secret_value_new((const char *)secret, (ptrdiff_t)secret_len, "text/plain");
    // Unlike secret_password_store_sync, this never unlocks, so it never prompts.
    SecretItem *item = secret_item_create_sync(collection, &SCHEMA, table, "BloodLabel",
                                               value, ITEM_CREATE_REPLACE, c.cancel, &error);
    secret_value_unref(value);
    g_hash_table_unref(table);
    free(name);
    g_object_unref(collection);
    if (!item) return finish(&c, failed(error, FAILED));
    g_object_unref(item);
    return finish(&c, 0);
}

// The length of the secret, which is copied to `out` if it fits.
static int64_t lookup(const uint8_t *account, size_t account_len, uint8_t *out, size_t cap,
                         uint32_t timeout_ms) {
    if (!valid_text(account, account_len)) return BAD_INPUT;
    Call c;
    int64_t result = start(&c, timeout_ms);
    if (result < 0) return result;
    char *name = strndup((const char *)account, account_len);
    GHashTable *table = attributes(name);
    GError *error = NULL;
    GList *items = secret_service_search_sync(c.service, &SCHEMA, table,
                                              SEARCH_ALL | SEARCH_LOAD_SECRETS, c.cancel, &error);
    g_hash_table_unref(table);
    free(name);
    if (error) return finish(&c, failed(error, FAILED));
    result = items ? NOT_FOUND : not_found(&c);
    for (GList *i = items; i; i = i->next) {
        if (secret_item_get_locked(i->data)) {
            result = LOCKED;
            continue;
        }
        SecretValue *value = secret_item_get_secret(i->data);
        if (!value) {
            result = FAILED;
            continue;
        }
        size_t length = 0;
        const char *bytes = secret_value_get(value, &length);
        if (length <= cap) memcpy(out, bytes, length);
        result = (int64_t)length;
        secret_value_unref(value);
        break;
    }
    free_items(items);
    return finish(&c, result);
}

static int64_t clear(const uint8_t *account, size_t account_len, uint32_t timeout_ms) {
    if (!valid_text(account, account_len)) return BAD_INPUT;
    Call c;
    int64_t result = start(&c, timeout_ms);
    if (result < 0) return result;
    char *name = strndup((const char *)account, account_len);
    GHashTable *table = attributes(name);
    GError *error = NULL;
    GList *items = secret_service_search_sync(c.service, &SCHEMA, table, SEARCH_ALL, c.cancel, &error);
    g_hash_table_unref(table);
    free(name);
    if (error) return finish(&c, failed(error, FAILED));
    result = items ? 0 : not_found(&c);
    for (GList *i = items; i; i = i->next) {
        if (secret_item_get_locked(i->data)) {
            result = LOCKED; // deleting it would prompt
        } else if (!secret_item_delete_sync(i->data, c.cancel, &error)) {
            result = failed(error, FAILED);
            break;
        }
    }
    free_items(items);
    return finish(&c, result);
}

static pthread_mutex_t one_at_a_time = PTHREAD_MUTEX_INITIALIZER;

int64_t bl_secret_store(const uint8_t *account, size_t account_len, const uint8_t *secret,
                        size_t secret_len, uint32_t timeout_ms) {
    pthread_mutex_lock(&one_at_a_time);
    int64_t result = store(account, account_len, secret, secret_len, timeout_ms);
    pthread_mutex_unlock(&one_at_a_time);
    return result;
}

int64_t bl_secret_lookup(const uint8_t *account, size_t account_len, uint8_t *out, size_t cap,
                         uint32_t timeout_ms) {
    pthread_mutex_lock(&one_at_a_time);
    int64_t result = lookup(account, account_len, out, cap, timeout_ms);
    pthread_mutex_unlock(&one_at_a_time);
    return result;
}

int64_t bl_secret_clear(const uint8_t *account, size_t account_len, uint32_t timeout_ms) {
    pthread_mutex_lock(&one_at_a_time);
    int64_t result = clear(account, account_len, timeout_ms);
    pthread_mutex_unlock(&one_at_a_time);
    return result;
}

#endif
