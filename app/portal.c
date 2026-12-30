// Asks the desktop portal for a folder: org.freedesktop.portal.FileChooser over D-Bus.
//
// libdbus-1 is loaded at run time, so the program starts without it. The few types and constants
// below are those of its public, stable ABI.
#include <stdint.h>

#if !defined(__linux__)

int64_t bl_portal_pick(const uint8_t *title, int64_t title_len, uint8_t *out, int64_t out_cap) {
    (void)title; (void)title_len; (void)out; (void)out_cap;
    return -2;
}
void bl_portal_stop(void) {}

#else

#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define CANCELLED (-1)
#define UNAVAILABLE (-2)

typedef struct DBusConnection DBusConnection;
typedef struct DBusMessage DBusMessage;
typedef struct { uint64_t opaque[32]; } Iter;
typedef struct { uint64_t opaque[16]; } Error;

#define X(ret, name, args) static ret (*p_##name) args;
#define FUNCTIONS \
    X(void, dbus_error_init, (Error *)) \
    X(void, dbus_error_free, (Error *)) \
    X(uint32_t, dbus_threads_init_default, (void)) \
    X(DBusConnection *, dbus_bus_get_private, (int, Error *)) \
    X(void, dbus_connection_set_exit_on_disconnect, (DBusConnection *, uint32_t)) \
    X(const char *, dbus_bus_get_unique_name, (DBusConnection *)) \
    X(void, dbus_bus_add_match, (DBusConnection *, const char *, Error *)) \
    X(DBusMessage *, dbus_message_new_method_call, (const char *, const char *, const char *, const char *)) \
    X(void, dbus_message_unref, (DBusMessage *)) \
    X(DBusMessage *, dbus_connection_send_with_reply_and_block, (DBusConnection *, DBusMessage *, int, Error *)) \
    X(uint32_t, dbus_connection_send, (DBusConnection *, DBusMessage *, uint32_t *)) \
    X(void, dbus_connection_flush, (DBusConnection *)) \
    X(uint32_t, dbus_connection_read_write, (DBusConnection *, int)) \
    X(DBusMessage *, dbus_connection_pop_message, (DBusConnection *)) \
    X(void, dbus_connection_close, (DBusConnection *)) \
    X(void, dbus_connection_unref, (DBusConnection *)) \
    X(uint32_t, dbus_message_is_signal, (DBusMessage *, const char *, const char *)) \
    X(const char *, dbus_message_get_path, (DBusMessage *)) \
    X(void, dbus_message_iter_init_append, (DBusMessage *, Iter *)) \
    X(uint32_t, dbus_message_iter_append_basic, (Iter *, int, const void *)) \
    X(uint32_t, dbus_message_iter_open_container, (Iter *, int, const char *, Iter *)) \
    X(uint32_t, dbus_message_iter_close_container, (Iter *, Iter *)) \
    X(uint32_t, dbus_message_iter_init, (DBusMessage *, Iter *)) \
    X(int, dbus_message_iter_get_arg_type, (Iter *)) \
    X(void, dbus_message_iter_get_basic, (Iter *, void *)) \
    X(void, dbus_message_iter_recurse, (Iter *, Iter *)) \
    X(uint32_t, dbus_message_iter_next, (Iter *))
FUNCTIONS
#undef X

static pthread_once_t once = PTHREAD_ONCE_INIT;
static int loaded;
static int stopped;

static void load(void) {
    void *lib = dlopen("libdbus-1.so.3", RTLD_NOW | RTLD_LOCAL);
    if (!lib) return;
#define X(ret, name, args) if (!(*(void **)&p_##name = dlsym(lib, #name))) return;
    FUNCTIONS
#undef X
    loaded = p_dbus_threads_init_default() != 0;
}

void bl_portal_stop(void) { __atomic_store_n(&stopped, 1, __ATOMIC_SEQ_CST); }

// One entry of the options, `name` -> variant of a basic type.
static void option(Iter *dict, const char *name, const char *signature, int type, const void *value) {
    Iter entry, variant;
    p_dbus_message_iter_open_container(dict, 'e', NULL, &entry);
    p_dbus_message_iter_append_basic(&entry, 's', &name);
    p_dbus_message_iter_open_container(&entry, 'v', signature, &variant);
    p_dbus_message_iter_append_basic(&variant, type, value);
    p_dbus_message_iter_close_container(&entry, &variant);
    p_dbus_message_iter_close_container(dict, &entry);
}

static void watch(DBusConnection *bus, const char *path) {
    char rule[512];
    snprintf(rule, sizeof rule, "type='signal',interface='org.freedesktop.portal.Request',member='Response',path='%s'", path);
    p_dbus_bus_add_match(bus, rule, NULL);
}

// The first of the chosen addresses in the answer `(u response, a{sv} results)`.
static int64_t chosen(DBusMessage *message, uint8_t *out, int64_t out_cap) {
    Iter top, results, entry, variant, list;
    uint32_t response = 2;
    if (!p_dbus_message_iter_init(message, &top) || p_dbus_message_iter_get_arg_type(&top) != 'u') return UNAVAILABLE;
    p_dbus_message_iter_get_basic(&top, &response);
    if (response != 0) return CANCELLED;
    if (!p_dbus_message_iter_next(&top) || p_dbus_message_iter_get_arg_type(&top) != 'a') return UNAVAILABLE;
    p_dbus_message_iter_recurse(&top, &results);
    while (p_dbus_message_iter_get_arg_type(&results) == 'e') {
        const char *key = NULL;
        p_dbus_message_iter_recurse(&results, &entry);
        if (p_dbus_message_iter_get_arg_type(&entry) == 's') p_dbus_message_iter_get_basic(&entry, &key);
        if (key && strcmp(key, "uris") == 0 && p_dbus_message_iter_next(&entry) && p_dbus_message_iter_get_arg_type(&entry) == 'v') {
            p_dbus_message_iter_recurse(&entry, &variant);
            if (p_dbus_message_iter_get_arg_type(&variant) != 'a') return UNAVAILABLE;
            p_dbus_message_iter_recurse(&variant, &list);
            if (p_dbus_message_iter_get_arg_type(&list) != 's') return CANCELLED;
            const char *uri = NULL;
            p_dbus_message_iter_get_basic(&list, &uri);
            size_t len = strlen(uri);
            if ((int64_t)len > out_cap) return UNAVAILABLE;
            memcpy(out, uri, len);
            return (int64_t)len;
        }
        p_dbus_message_iter_next(&results);
    }
    return UNAVAILABLE;
}

static int64_t ask(DBusConnection *bus, const char *title, uint8_t *out, int64_t out_cap) {
    static unsigned count;
    char token[64], sender[256], path[400];
    const char *name = p_dbus_bus_get_unique_name(bus);
    if (!name || name[0] != ':' || strlen(name) >= sizeof sender) return UNAVAILABLE;
    size_t i = 0;
    for (; name[i + 1]; i++) sender[i] = name[i + 1] == '.' ? '_' : name[i + 1];
    sender[i] = 0;
    snprintf(token, sizeof token, "bloodlabel%ld_%u", (long)getpid(), __atomic_add_fetch(&count, 1, __ATOMIC_SEQ_CST));
    snprintf(path, sizeof path, "/org/freedesktop/portal/desktop/request/%s/%s", sender, token);
    // Watched before the call, so that a quick answer is not missed.
    watch(bus, path);

    DBusMessage *call = p_dbus_message_new_method_call("org.freedesktop.portal.Desktop", "/org/freedesktop/portal/desktop",
        "org.freedesktop.portal.FileChooser", "OpenFile");
    if (!call) return UNAVAILABLE;
    Iter args, dict;
    const char *parent = "", *token_value = token;
    uint32_t yes = 1;
    p_dbus_message_iter_init_append(call, &args);
    p_dbus_message_iter_append_basic(&args, 's', &parent);
    p_dbus_message_iter_append_basic(&args, 's', &title);
    p_dbus_message_iter_open_container(&args, 'a', "{sv}", &dict);
    option(&dict, "handle_token", "s", 's', &token_value);
    option(&dict, "directory", "b", 'b', &yes);
    option(&dict, "modal", "b", 'b', &yes);
    p_dbus_message_iter_close_container(&args, &dict);
    Error error;
    p_dbus_error_init(&error);
    DBusMessage *reply = p_dbus_connection_send_with_reply_and_block(bus, call, 10000, &error);
    p_dbus_message_unref(call);
    if (!reply) { p_dbus_error_free(&error); return UNAVAILABLE; }
    // Old portals name the request differently.
    Iter top;
    if (p_dbus_message_iter_init(reply, &top) && p_dbus_message_iter_get_arg_type(&top) == 'o') {
        const char *handle = NULL;
        p_dbus_message_iter_get_basic(&top, &handle);
        if (handle && strcmp(handle, path) != 0 && strlen(handle) < sizeof path) {
            memcpy(path, handle, strlen(handle) + 1);
            watch(bus, path);
        }
    }
    p_dbus_message_unref(reply);

    for (;;) {
        DBusMessage *message;
        while ((message = p_dbus_connection_pop_message(bus))) {
            const char *from = p_dbus_message_get_path(message);
            if (p_dbus_message_is_signal(message, "org.freedesktop.portal.Request", "Response") && from && strcmp(from, path) == 0) {
                int64_t result = chosen(message, out, out_cap);
                p_dbus_message_unref(message);
                return result;
            }
            p_dbus_message_unref(message);
        }
        if (__atomic_load_n(&stopped, __ATOMIC_SEQ_CST)) {
            DBusMessage *close = p_dbus_message_new_method_call("org.freedesktop.portal.Desktop", path, "org.freedesktop.portal.Request", "Close");
            if (close) {
                p_dbus_connection_send(bus, close, NULL);
                p_dbus_connection_flush(bus);
                p_dbus_message_unref(close);
            }
            return CANCELLED;
        }
        if (!p_dbus_connection_read_write(bus, 100)) return UNAVAILABLE;
    }
}

// Waits until the user chose a folder or closed the dialog. Writes the `file://` address of the
// folder into `out` and returns its length, -1 when the user chose none, -2 without a portal.
int64_t bl_portal_pick(const uint8_t *title, int64_t title_len, uint8_t *out, int64_t out_cap) {
    pthread_once(&once, load);
    if (!loaded || title_len < 0 || title_len > 200) return UNAVAILABLE;
    char text[201];
    memcpy(text, title, (size_t)title_len);
    text[title_len] = 0;
    Error error;
    p_dbus_error_init(&error);
    DBusConnection *bus = p_dbus_bus_get_private(0, &error);
    if (!bus) { p_dbus_error_free(&error); return UNAVAILABLE; }
    p_dbus_connection_set_exit_on_disconnect(bus, 0);
    int64_t result = ask(bus, text, out, out_cap);
    p_dbus_connection_close(bus);
    p_dbus_connection_unref(bus);
    return result;
}

#endif
