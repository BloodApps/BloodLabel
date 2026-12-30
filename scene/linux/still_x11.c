// A plain X11 window with one picture, for a computer without any usable graphics driver: `ui`
// cannot open its window there. Core X11 only, the picture is drawn by the processor.
#define _POSIX_C_SOURCE 200809L // clock_gettime under -std=c23
#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#if defined(__linux__) && __has_include(<xcb/xcb.h>)
#include <poll.h>
#include <time.h>
#include <xcb/xcb.h>

static xcb_atom_t atom(xcb_connection_t *c, const char *name) {
    xcb_intern_atom_reply_t *r = xcb_intern_atom_reply(c, xcb_intern_atom(c, 0, (uint16_t)strlen(name), name), NULL);
    xcb_atom_t a = r ? r->atom : XCB_ATOM_NONE;
    free(r);
    return a;
}

static int64_t millis(void) {
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (int64_t)t.tv_sec * 1000 + t.tv_nsec / 1000000;
}

// Shows `rgba` (w by h) until the window is closed or Escape is pressed, or for `limit_ms` when that
// is not 0. With a limit it also reads the window back. 0: shown; 1: shown and read back the same;
// -1: no X11 display; -2: the display cannot take the picture.
int64_t br_scene_still_window(const uint8_t *rgba, size_t len, uint32_t w, uint32_t h,
                              const uint8_t *title, size_t title_len, uint32_t limit_ms) {
    if (!w || !h || w > 4096 || h > 4096 || len < (size_t)w * h * 4) return -2;
    int screen_no = 0;
    xcb_connection_t *c = xcb_connect(NULL, &screen_no);
    if (!c || xcb_connection_has_error(c)) { if (c) xcb_disconnect(c); return -1; }
    xcb_screen_iterator_t it = xcb_setup_roots_iterator(xcb_get_setup(c));
    for (int i = 0; i < screen_no; i++) xcb_screen_next(&it);
    xcb_screen_t *screen = it.data;
    // Only the common layout: 24 bit colour in 32 bit pixels.
    if (!screen || screen->root_depth != 24 || xcb_get_setup(c)->image_byte_order != XCB_IMAGE_ORDER_LSB_FIRST) {
        xcb_disconnect(c);
        return -2;
    }
    size_t bytes = (size_t)w * h * 4;
    uint8_t *bgra = malloc(bytes);
    if (!bgra) { xcb_disconnect(c); return -2; }
    for (size_t i = 0; i < bytes; i += 4) {
        bgra[i] = rgba[i + 2]; bgra[i + 1] = rgba[i + 1]; bgra[i + 2] = rgba[i]; bgra[i + 3] = 0;
    }
    xcb_window_t win = xcb_generate_id(c);
    uint32_t values[2] = { screen->black_pixel, XCB_EVENT_MASK_EXPOSURE | XCB_EVENT_MASK_KEY_PRESS };
    xcb_create_window(c, XCB_COPY_FROM_PARENT, win, screen->root, 0, 0, (uint16_t)w, (uint16_t)h, 0,
                      XCB_WINDOW_CLASS_INPUT_OUTPUT, screen->root_visual, XCB_CW_BACK_PIXEL | XCB_CW_EVENT_MASK, values);
    xcb_change_property(c, XCB_PROP_MODE_REPLACE, win, XCB_ATOM_WM_NAME, XCB_ATOM_STRING, 8, (uint32_t)title_len, title);
    xcb_atom_t protocols = atom(c, "WM_PROTOCOLS"), del = atom(c, "WM_DELETE_WINDOW");
    xcb_change_property(c, XCB_PROP_MODE_REPLACE, win, protocols, XCB_ATOM_ATOM, 32, 1, &del);
    xcb_gcontext_t gc = xcb_generate_id(c);
    xcb_create_gc(c, gc, win, 0, NULL);
    xcb_map_window(c, win);
    xcb_flush(c);

    int64_t end = limit_ms ? millis() + limit_ms : 0;
    int64_t result = 0;
    int open = 1, drawn = 0;
    // One request cannot carry a large picture, so it goes over in bands of lines.
    uint32_t most = xcb_get_maximum_request_length(c) * 4u - 64u;
    uint32_t band = most / (w * 4u);
    while (open && !xcb_connection_has_error(c)) {
        xcb_generic_event_t *ev;
        while ((ev = xcb_poll_for_event(c))) {
            uint8_t type = ev->response_type & 0x7F;
            if (type == XCB_EXPOSE) {
                for (uint32_t y = 0; y < h; y += band) {
                    uint32_t lines = h - y < band ? h - y : band;
                    xcb_put_image(c, XCB_IMAGE_FORMAT_Z_PIXMAP, win, gc, (uint16_t)w, (uint16_t)lines, 0, (int16_t)y, 0,
                                  screen->root_depth, lines * w * 4u, bgra + (size_t)y * w * 4u);
                }
                xcb_flush(c);
                drawn = 1;
            } else if (type == XCB_KEY_PRESS) {
                if (((xcb_key_press_event_t *)ev)->detail == 9) open = 0; // Escape
            } else if (type == XCB_CLIENT_MESSAGE) {
                if (((xcb_client_message_event_t *)ev)->data.data32[0] == del) open = 0;
            }
            free(ev);
        }
        if (end && millis() >= end) break;
        struct pollfd p = { .fd = xcb_get_file_descriptor(c), .events = POLLIN };
        if (open && poll(&p, 1, end ? 50 : -1) > 0 && (p.revents & (POLLHUP | POLLERR))) break;
    }
    if (end && drawn) {
        xcb_get_image_reply_t *r = xcb_get_image_reply(c,
            xcb_get_image(c, XCB_IMAGE_FORMAT_Z_PIXMAP, win, 0, 0, (uint16_t)w, (uint16_t)h, ~0u), NULL);
        if (r && (size_t)xcb_get_image_data_length(r) >= bytes) {
            const uint8_t *got = xcb_get_image_data(r);
            size_t wrong = 0;
            for (size_t i = 0; i < bytes; i += 4)
                wrong += got[i] != bgra[i] || got[i + 1] != bgra[i + 1] || got[i + 2] != bgra[i + 2];
            // A window partly off the screen reads back black there.
            result = wrong < (size_t)w * h / 20 ? 1 : -2;
        } else {
            result = -2;
        }
        free(r);
    } else if (end) {
        result = -2;
    }
    free(bgra);
    xcb_disconnect(c);
    return result;
}
#else
int64_t br_scene_still_window(const uint8_t *rgba, size_t len, uint32_t w, uint32_t h,
                              const uint8_t *title, size_t title_len, uint32_t limit_ms) {
    (void)rgba; (void)len; (void)w; (void)h; (void)title; (void)title_len; (void)limit_ms;
    return -1;
}
#endif
