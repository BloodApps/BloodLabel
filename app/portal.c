// Asks the desktop portal for a folder or for files: org.freedesktop.portal.FileChooser over D-Bus.
//
// libdbus-1 is loaded at run time, so the program starts without it. The few types and constants
// below are those of its public, stable ABI.
#include <stdint.h>

#if !defined(__linux__)

int64_t bl_portal_pick(uint8_t files, const uint8_t *title, int64_t title_len, uint8_t *out, int64_t out_cap) {
    (void)files; (void)title; (void)title_len; (void)out; (void)out_cap;
    return -2;
}
void bl_portal_stop(void) {}

#else

#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#define CANCELLED (-1)
#define UNAVAILABLE (-2)

#define PORTAL "org.freedesktop.portal.Desktop"
#define REQUEST "org.freedesktop.portal.Request"

// The message types of D-Bus.
#define METHOD_RETURN 2
#define METHOD_ERROR 3

// How long the portal may take to accept the call. The user may take as long as they want.
#define ACCEPT_SECONDS 10
// How long one wait lasts, and so how late the end of the app is noticed.
#define WAIT_MS 100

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
    X(uint32_t, dbus_connection_send, (DBusConnection *, DBusMessage *, uint32_t *)) \
    X(void, dbus_connection_flush, (DBusConnection *)) \
    X(uint32_t, dbus_connection_read_write, (DBusConnection *, int)) \
    X(DBusMessage *, dbus_connection_pop_message, (DBusConnection *)) \
    X(void, dbus_connection_close, (DBusConnection *)) \
    X(void, dbus_connection_unref, (DBusConnection *)) \
    X(uint32_t, dbus_message_is_signal, (DBusMessage *, const char *, const char *)) \
    X(int, dbus_message_get_type, (DBusMessage *)) \
    X(uint32_t, dbus_message_get_reply_serial, (DBusMessage *)) \
    X(const char *, dbus_message_get_sender, (DBusMessage *)) \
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
    snprintf(rule, sizeof rule, "type='signal',sender='" PORTAL "',interface='" REQUEST "',member='Response',path='%s'", path);
    p_dbus_bus_add_match(bus, rule, NULL);
}

// The chosen addresses in the answer `(u response, a{sv} results)`, one per line. A percent-encoded
// address has no line break. Without `many`, only the first.
static int64_t chosen(DBusMessage *message, int many, uint8_t *out, int64_t out_cap) {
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
            int64_t length = 0;
            while (p_dbus_message_iter_get_arg_type(&list) == 's') {
                const char *uri = NULL;
                p_dbus_message_iter_get_basic(&list, &uri);
                size_t len = strlen(uri);
                // The line break and the address must fit.
                // What no longer fits is left out. The room is far more than the app takes in one go.
                if (len >= (size_t)(out_cap - length)) break;
                if (length) out[length++] = '\n';
                memcpy(out + length, uri, len);
                length += (int64_t)len;
                if (!many || !p_dbus_message_iter_next(&list)) break;
            }
            return length ? length : CANCELLED;
        }
        p_dbus_message_iter_next(&results);
    }
    return UNAVAILABLE;
}

// Closes the dialog of the request `path`.
static void close_request(DBusConnection *bus, const char *path) {
    DBusMessage *close = p_dbus_message_new_method_call(PORTAL, path, REQUEST, "Close");
    if (!close) return;
    p_dbus_connection_send(bus, close, NULL);
    p_dbus_connection_flush(bus);
    p_dbus_message_unref(close);
}

static int64_t seconds(void) {
    struct timespec now;
    clock_gettime(CLOCK_MONOTONIC, &now);
    return (int64_t)now.tv_sec;
}

// Sends the call that opens the dialog. Returns its serial number, 0 when it cannot be sent.
static uint32_t open_dialog(DBusConnection *bus, int files, const char *title, const char *token) {
    DBusMessage *call = p_dbus_message_new_method_call(PORTAL, "/org/freedesktop/portal/desktop", "org.freedesktop.portal.FileChooser", "OpenFile");
    if (!call) return 0;
    Iter args, dict;
    const char *parent = "";
    uint32_t yes = 1, serial = 0;
    p_dbus_message_iter_init_append(call, &args);
    p_dbus_message_iter_append_basic(&args, 's', &parent);
    p_dbus_message_iter_append_basic(&args, 's', &title);
    p_dbus_message_iter_open_container(&args, 'a', "{sv}", &dict);
    option(&dict, "handle_token", "s", 's', &token);
    option(&dict, files ? "multiple" : "directory", "b", 'b', &yes);
    option(&dict, "modal", "b", 'b', &yes);
    p_dbus_message_iter_close_container(&args, &dict);
    if (!p_dbus_connection_send(bus, call, &serial)) serial = 0;
    p_dbus_message_unref(call);
    return serial;
}

static int64_t ask(DBusConnection *bus, int files, const char *title, uint8_t *out, int64_t out_cap) {
    static unsigned count;
    char token[64], sender[256], path[400];
    // The unique name of the portal, known from its reply. Only it may answer.
    char portal[256] = "";
    const char *name = p_dbus_bus_get_unique_name(bus);
    if (!name || name[0] != ':' || strlen(name) >= sizeof sender) return UNAVAILABLE;
    size_t i = 0;
    for (; name[i + 1]; i++) sender[i] = name[i + 1] == '.' ? '_' : name[i + 1];
    sender[i] = 0;
    snprintf(token, sizeof token, "bloodlabel%ld_%u", (long)getpid(), __atomic_add_fetch(&count, 1, __ATOMIC_SEQ_CST));
    snprintf(path, sizeof path, "/org/freedesktop/portal/desktop/request/%s/%s", sender, token);
    // Watched before the call, so that a quick answer is not missed.
    watch(bus, path);
    uint32_t serial = open_dialog(bus, files, title, token);
    if (!serial) return UNAVAILABLE;
    int64_t started = seconds();
    // An answer that came before the reply to the call.
    DBusMessage *early = NULL;
    int64_t result = UNAVAILABLE;

    // Nothing here waits longer than WAIT_MS, so that the app can end at any time.
    for (;;) {
        DBusMessage *message;
        while ((message = p_dbus_connection_pop_message(bus))) {
            int type = p_dbus_message_get_type(message);
            const char *from = p_dbus_message_get_sender(message);
            if (!portal[0] && (type == METHOD_RETURN || type == METHOD_ERROR) && p_dbus_message_get_reply_serial(message) == serial) {
                if (type == METHOD_ERROR || !from || strlen(from) >= sizeof portal) { p_dbus_message_unref(message); goto end; }
                memcpy(portal, from, strlen(from) + 1);
                // Old portals name the request differently.
                Iter top;
                if (p_dbus_message_iter_init(message, &top) && p_dbus_message_iter_get_arg_type(&top) == 'o') {
                    const char *handle = NULL;
                    p_dbus_message_iter_get_basic(&top, &handle);
                    if (handle && strcmp(handle, path) != 0 && strlen(handle) < sizeof path) {
                        memcpy(path, handle, strlen(handle) + 1);
                        watch(bus, path);
                    }
                }
                p_dbus_message_unref(message);
                message = early;
                early = NULL;
                if (!message) continue;
                from = p_dbus_message_get_sender(message);
            }
            const char *about = p_dbus_message_get_path(message);
            if (p_dbus_message_is_signal(message, REQUEST, "Response") && from && about && strcmp(about, path) == 0) {
                if (!portal[0]) {
                    if (early) p_dbus_message_unref(early);
                    early = message;
                    continue;
                }
                if (strcmp(from, portal) == 0) {
                    result = chosen(message, files, out, out_cap);
                    p_dbus_message_unref(message);
                    goto end;
                }
            }
            p_dbus_message_unref(message);
        }
        if (__atomic_load_n(&stopped, __ATOMIC_SEQ_CST)) { close_request(bus, path); result = CANCELLED; goto end; }
        if (!portal[0] && seconds() - started >= ACCEPT_SECONDS) { close_request(bus, path); goto end; }
        if (!p_dbus_connection_read_write(bus, WAIT_MS)) goto end;
    }
end:
    if (early) p_dbus_message_unref(early);
    return result;
}

// Waits until the user chose a folder, or with `files` several files, or closed the dialog. Writes
// the `file://` addresses into `out`, one per line, and returns their length, -1 when the user chose
// none, -2 without a portal.
int64_t bl_portal_pick(uint8_t files, const uint8_t *title, int64_t title_len, uint8_t *out, int64_t out_cap) {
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
    int64_t result = ask(bus, files != 0, text, out, out_cap);
    p_dbus_connection_close(bus);
    p_dbus_connection_unref(bus);
    return result;
}

#endif
