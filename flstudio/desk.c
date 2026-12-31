// The windows of another program for desk.blood, through X11. FL Studio under Wine has X11 windows,
// also on a Wayland desktop.
//
// libX11 is opened at run time and the few types are declared here, so building needs no
// development package, and a computer without it gets an error instead of not starting.
//
// Blood may call every function from several threads. Each call has a connection of its own.

#include <stddef.h>
#include <stdint.h>

// The same numbers as `check_desk` in desk.blood.
#define NO_DESKTOP (-1)
#define NO_WINDOW (-2)
#define TOO_MANY (-3)

#ifndef __linux__

int64_t bl_desk_windows(const uint8_t *display, size_t display_length, uint64_t pid, uint8_t *out,
                        size_t cap) {
    (void)display, (void)display_length, (void)pid, (void)out, (void)cap;
    return NO_DESKTOP;
}
int64_t bl_desk_close(const uint8_t *display, size_t display_length, uint64_t window) {
    (void)display, (void)display_length, (void)window;
    return NO_DESKTOP;
}
int64_t bl_desk_demo(const uint8_t *display, size_t display_length, const uint8_t *title,
                     size_t length, uint64_t off) {
    (void)display, (void)display_length, (void)title, (void)length, (void)off;
    return NO_DESKTOP;
}

#else

#include <dlfcn.h>
#include <pthread.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

// --- The part of Xlib's interface used here ---

typedef struct Display Display;
typedef unsigned long XID;
typedef unsigned long Atom;

typedef struct {
    int type;
    Display *display;
    XID resource;
    unsigned long serial;
    unsigned char error_code, request_code, minor_code;
} ErrorEvent;

typedef union {
    int type;
    struct {
        int type;
        unsigned long serial;
        int send_event;
        Display *display;
        XID window;
        Atom message_type;
        int format;
        long data[5];
    } message;
    long pad[24];
} Event;

typedef struct {
    int x, y, width, height, border_width, depth;
    void *visual;
    XID root;
    int window_class, bit_gravity, win_gravity, backing_store;
    unsigned long backing_planes, backing_pixel;
    int save_under;
    XID colormap;
    int map_installed, map_state;
    long all_event_masks, your_event_mask, do_not_propagate_mask;
    int override_redirect;
    void *screen;
} Attributes;

typedef int (*error_handler)(Display *, ErrorEvent *);
typedef void (*exit_handler)(Display *, void *);

#define ANY_TYPE 0
#define ATOM_CARDINAL 6
#define ATOM_STRING 31
#define ATOM_WM_NAME 39
#define VIEWABLE 2
#define MAP_NOTIFY 19
#define CLIENT_MESSAGE 33
#define STRUCTURE_NOTIFY (1L << 17)
#define REVERT_TO_PARENT 2

#define SYMBOLS(X)                                                                                 \
    X(int, XInitThreads, (void))                                                                   \
    X(Display *, XOpenDisplay, (const char *))                                                     \
    X(int, XCloseDisplay, (Display *))                                                             \
    X(error_handler, XSetErrorHandler, (error_handler))                                            \
    X(XID, XDefaultRootWindow, (Display *))                                                        \
    X(Atom, XInternAtom, (Display *, const char *, int))                                           \
    X(int, XGetWindowProperty, (Display *, XID, Atom, long, long, int, Atom, Atom *, int *,        \
                                unsigned long *, unsigned long *, unsigned char **))               \
    X(int, XFree, (void *))                                                                        \
    X(int, XQueryTree, (Display *, XID, XID *, XID *, XID **, unsigned *))                         \
    X(int, XGetWindowAttributes, (Display *, XID, Attributes *))                                   \
    X(int, XGetInputFocus, (Display *, XID *, int *))                                              \
    X(int, XSendEvent, (Display *, XID, int, long, Event *))                                       \
    X(int, XSync, (Display *, int))                                                                \
    X(XID, XCreateSimpleWindow, (Display *, XID, int, int, unsigned, unsigned, unsigned,           \
                                 unsigned long, unsigned long))                                    \
    X(int, XChangeProperty, (Display *, XID, Atom, Atom, int, int, const unsigned char *, int))    \
    X(int, XSetWMProtocols, (Display *, XID, Atom *, int))                                         \
    X(int, XSelectInput, (Display *, XID, long))                                                   \
    X(int, XMapWindow, (Display *, XID))                                                           \
    X(int, XSetInputFocus, (Display *, XID, int, unsigned long))                                   \
    X(int, XNextEvent, (Display *, Event *))

#define DECLARE(ret, name, args) static ret(*name) args;
SYMBOLS(DECLARE)
// Only newer versions have it.
static void (*XSetIOErrorExitHandler)(Display *, exit_handler, void *);

static int loaded;

static void load_library(void) {
    void *library = dlopen("libX11.so.6", RTLD_NOW | RTLD_LOCAL);
    if (!library) return;
    int complete = 1;
#define LOAD(ret, name, args)                                                                      \
    *(void **)(&name) = dlsym(library, #name);                                                     \
    if (!name) complete = 0;
    SYMBOLS(LOAD)
    *(void **)(&XSetIOErrorExitHandler) = dlsym(library, "XSetIOErrorExitHandler");
    if (complete) XInitThreads();
    loaded = complete;
}

// --- A connection for one call ---

// Xlib has one error handler for the whole program, and its default one ends the program. So ours is
// there only during a call, and leaves the errors of other connections, such as that of the app's
// own window, to the one before. The lock keeps two calls from mixing this up.
static pthread_mutex_t calling = PTHREAD_MUTEX_INITIALIZER;
static Display *ours;
static error_handler before;

static int on_error(Display *d, ErrorEvent *event) {
    if (d == ours) return 0; // A window can go away at any time. The results of the calls say so.
    return before ? before(d, event) : 0;
}

// Without this a lost connection would end the program.
static void stay(Display *d, void *data) { (void)d, (void)data; }

static Display *connect_to(const uint8_t *display, size_t length) {
    char name[256];
    static pthread_once_t once = PTHREAD_ONCE_INIT;
    pthread_once(&once, load_library);
    if (!loaded || length >= sizeof name) return NULL;
    memcpy(name, display, length);
    name[length] = 0;
    Display *d = XOpenDisplay(length ? name : NULL);
    if (d && XSetIOErrorExitHandler) XSetIOErrorExitHandler(d, stay, NULL);
    return d;
}

static Display *begin(const uint8_t *display, size_t length) {
    pthread_mutex_lock(&calling);
    ours = connect_to(display, length);
    if (!ours) {
        pthread_mutex_unlock(&calling);
        return NULL;
    }
    before = XSetErrorHandler(on_error);
    return ours;
}

static void end(Display *d) {
    XSync(d, 0);
    error_handler current = XSetErrorHandler(before);
    // Somebody else has set one meanwhile, which has to stay.
    if (current != on_error) XSetErrorHandler(current);
    XCloseDisplay(d);
    ours = NULL;
    pthread_mutex_unlock(&calling);
}

// --- Looking ---

// A property of a window, to be freed with XFree, or NULL. `format` is 8 for text and 32 for
// numbers, which Xlib gives as `long`.
static void *property(Display *d, XID window, Atom name, int format, Atom *type,
                      unsigned long *count) {
    int found = 0;
    unsigned long rest = 0;
    unsigned char *data = NULL;
    *count = 0;
    if (XGetWindowProperty(d, window, name, 0, 65536, 0, ANY_TYPE, type, &found, count, &rest,
                           &data) != 0)
        return NULL;
    if (data && found == format && *count > 0) return data;
    if (data) XFree(data);
    *count = 0;
    return NULL;
}

// The first number of a property, or 0.
static unsigned long number(Display *d, XID window, const char *name) {
    Atom type;
    unsigned long count, value = 0;
    unsigned long *data = property(d, window, XInternAtom(d, name, 0), 32, &type, &count);
    if (data) {
        value = data[0];
        XFree(data);
    }
    return value;
}

#define MAX_TITLE 1000

#define MWM_HINTS_FUNCTIONS 1
#define MWM_FUNC_ALL 1
#define MWM_FUNC_CLOSE 32

// Whether the program has switched this window off, as Windows does with the window behind a modal
// dialog. Wine then takes the close button from the hints for the window manager.
static int switched_off(Display *d, XID window) {
    Atom type;
    unsigned long count;
    unsigned long *hints =
        property(d, window, XInternAtom(d, "_MOTIF_WM_HINTS", 0), 32, &type, &count);
    if (!hints) return 0;
    int off = count >= 2 && (hints[0] & MWM_HINTS_FUNCTIONS) != 0 &&
              (hints[1] & (MWM_FUNC_ALL | MWM_FUNC_CLOSE)) == 0;
    XFree(hints);
    return off;
}

// Writes the title as UTF-8 and returns its length.
static size_t title_of(Display *d, XID window, char *out) {
    Atom type;
    unsigned long count;
    size_t length = 0;
    unsigned char *text = property(d, window, XInternAtom(d, "_NET_WM_NAME", 0), 8, &type, &count);
    if (!text) text = property(d, window, ATOM_WM_NAME, 8, &type, &count);
    if (!text) return 0;
    for (unsigned long i = 0; i < count && text[i] && length < MAX_TITLE; i++) {
        if (type == ATOM_STRING && text[i] >= 0x80) { // Latin-1
            out[length++] = (char)(0xC0 | text[i] >> 6);
            out[length++] = (char)(0x80 | (text[i] & 0x3F));
        } else {
            out[length++] = (char)text[i];
        }
    }
    XFree(text);
    return length;
}

// Writes `number TAB focused TAB off TAB title NUL` for each window of `pid`. Returns the length.
static int64_t list_windows(Display *d, uint64_t pid, uint8_t *out, size_t cap) {
    XID root = XDefaultRootWindow(d), parent, focus = 0;
    Atom type;
    unsigned long count = 0;
    int revert;
    size_t length = 0;
    XID *list = property(d, root, XInternAtom(d, "_NET_CLIENT_LIST", 0), 32, &type, &count);
    int managed = list != NULL;
    if (managed) {
        focus = number(d, root, "_NET_ACTIVE_WINDOW");
    } else {
        // Without a window manager every window is directly in the root window.
        unsigned children = 0;
        if (!XQueryTree(d, root, &root, &parent, &list, &children)) return NO_DESKTOP;
        count = children;
        XGetInputFocus(d, &focus, &revert);
    }
    for (unsigned long i = 0; i < count; i++) {
        Attributes about;
        if (number(d, list[i], "_NET_WM_PID") != pid) continue;
        // A window manager lists only real windows. Programs also have hidden ones.
        if (!managed && (!XGetWindowAttributes(d, list[i], &about) || about.map_state != VIEWABLE))
            continue;
        char line[MAX_TITLE + 40];
        int head = snprintf(line, 40, "%lu\t%d\t%d\t", list[i], list[i] == focus,
                            switched_off(d, list[i]));
        size_t all = (size_t)head + title_of(d, list[i], line + head);
        line[all++] = 0;
        if (length + all > cap) {
            XFree(list);
            return TOO_MANY;
        }
        memcpy(out + length, line, all);
        length += all;
    }
    if (list) XFree(list);
    return (int64_t)length;
}

int64_t bl_desk_windows(const uint8_t *display, size_t display_length, uint64_t pid, uint8_t *out,
                        size_t cap) {
    Display *d = begin(display, display_length);
    if (!d) return NO_DESKTOP;
    int64_t result = list_windows(d, pid, out, cap);
    end(d);
    return result;
}

// --- Closing ---

int64_t bl_desk_close(const uint8_t *display, size_t display_length, uint64_t window) {
    Display *d = begin(display, display_length);
    if (!d) return NO_DESKTOP;
    int64_t result = NO_WINDOW;
    Attributes about;
    if (window != 0 && XGetWindowAttributes(d, (XID)window, &about)) {
        // What a window manager sends for the X button. The program decides what it does then.
        Event event;
        memset(&event, 0, sizeof event);
        event.message.type = CLIENT_MESSAGE;
        event.message.window = (XID)window;
        event.message.message_type = XInternAtom(d, "WM_PROTOCOLS", 0);
        event.message.format = 32;
        event.message.data[0] = (long)XInternAtom(d, "WM_DELETE_WINDOW", 0);
        if (XSendEvent(d, (XID)window, 0, 0, &event)) result = 0;
    }
    end(d);
    return result;
}

// --- A window for the test ---

static void *demo_loop(void *data) {
    Display *d = data;
    Event event;
    do {
        XNextEvent(d, &event);
        if (event.type == MAP_NOTIFY) {
            XID window = ((XID *)event.pad)[5]; // XMapEvent.window
            XSetInputFocus(d, window, REVERT_TO_PARENT, 0);
        }
    } while (event.type != CLIENT_MESSAGE);
    XCloseDisplay(d); // This removes the window.
    return NULL;
}

int64_t bl_desk_demo(const uint8_t *display, size_t display_length, const uint8_t *title,
                     size_t length, uint64_t off) {
    Display *d = connect_to(display, display_length);
    if (!d) return NO_DESKTOP;
    XID window = XCreateSimpleWindow(d, XDefaultRootWindow(d), 0, 0, 200, 100, 0, 0, 0);
    unsigned long pid = (unsigned long)getpid();
    Atom gone = XInternAtom(d, "WM_DELETE_WINDOW", 0);
    XChangeProperty(d, window, XInternAtom(d, "_NET_WM_NAME", 0), XInternAtom(d, "UTF8_STRING", 0),
                    8, 0, title, (int)length);
    XChangeProperty(d, window, XInternAtom(d, "_NET_WM_PID", 0), ATOM_CARDINAL, 32, 0,
                    (const unsigned char *)&pid, 1);
    XSetWMProtocols(d, window, &gone, 1);
    if (off) {
        // As Wine marks a switched off window: it can only be moved.
        const unsigned long hints[5] = {MWM_HINTS_FUNCTIONS, 4, 0, 0, 0};
        Atom motif = XInternAtom(d, "_MOTIF_WM_HINTS", 0);
        XChangeProperty(d, window, motif, motif, 32, 0, (const unsigned char *)hints, 5);
    }
    XSelectInput(d, window, STRUCTURE_NOTIFY);
    XMapWindow(d, window);
    XSync(d, 0);
    pthread_t thread;
    if (pthread_create(&thread, NULL, demo_loop, d) != 0) {
        XCloseDisplay(d);
        return NO_DESKTOP;
    }
    pthread_detach(thread);
    return (int64_t)window;
}

#endif
