// Files dragged onto the window on X11: the receiving side of XDND, version 5. Include it after
// xcb and br_drop.h.
#pragma once
#include <stdlib.h>
#include <string.h>

#define BR_XDND_VERSION 5u

// One drag at a time: the pointer is in one place.
typedef struct BrXdnd {
    xcb_window_t window, source; // `source` is 0 while nothing is dragged over `window`
    bool         files;          // the source offers a list of addresses
    xcb_atom_t   aware, enter, position, status, leave, drop, finished, selection, copy, types, mime, prop;
} BrXdnd;

static BrXdnd br_xdnd;

static xcb_atom_t br_xdnd_atom(xcb_connection_t *c, const char *name) {
    xcb_intern_atom_reply_t *r = xcb_intern_atom_reply(c, xcb_intern_atom(c, 0, (uint16_t)strlen(name), name), NULL);
    xcb_atom_t a = r ? r->atom : XCB_ATOM_NONE;
    free(r);
    return a;
}

// Says that `window` takes drops.
static void br_xdnd_open(xcb_connection_t *c, xcb_window_t window) {
    if (!br_drop_wanted()) return;
    BrXdnd *d = &br_xdnd;
    memset(d, 0, sizeof(*d));
    d->window = window;
    d->aware = br_xdnd_atom(c, "XdndAware");
    d->enter = br_xdnd_atom(c, "XdndEnter");
    d->position = br_xdnd_atom(c, "XdndPosition");
    d->status = br_xdnd_atom(c, "XdndStatus");
    d->leave = br_xdnd_atom(c, "XdndLeave");
    d->drop = br_xdnd_atom(c, "XdndDrop");
    d->finished = br_xdnd_atom(c, "XdndFinished");
    d->selection = br_xdnd_atom(c, "XdndSelection");
    d->copy = br_xdnd_atom(c, "XdndActionCopy");
    d->types = br_xdnd_atom(c, "XdndTypeList");
    d->mime = br_xdnd_atom(c, BR_DROP_MIME);
    d->prop = br_xdnd_atom(c, "BLOOD_UI_DROP");
    uint32_t version = BR_XDND_VERSION;
    xcb_change_property(c, XCB_PROP_MODE_REPLACE, window, d->aware, XCB_ATOM_ATOM, 32u, 1u, &version);
}

// `XdndStatus` and `XdndFinished` to the source.
static void br_xdnd_answer(xcb_connection_t *c, xcb_atom_t type, uint32_t yes, uint32_t action) {
    BrXdnd *d = &br_xdnd;
    xcb_client_message_event_t m;
    memset(&m, 0, sizeof(m));
    m.response_type = XCB_CLIENT_MESSAGE;
    m.format = 32;
    m.window = d->source;
    m.type = type;
    m.data.data32[0] = d->window;
    m.data.data32[1] = yes;
    if (type == d->status) m.data.data32[4] = action;
    else m.data.data32[2] = action;
    xcb_send_event(c, 0, d->source, XCB_EVENT_MASK_NO_EVENT, (const char *)&m);
    xcb_flush(c);
}

static void br_xdnd_end(void) {
    br_xdnd.source = 0;
    br_xdnd.files = false;
    br_drop_hover(0);
}

static void br_xdnd_message(xcb_connection_t *c, const xcb_client_message_event_t *m) {
    BrXdnd *d = &br_xdnd;
    if (!d->window || m->window != d->window || m->format != 32) return;
    const uint32_t *v = m->data.data32;
    if (m->type == d->enter) {
        d->source = v[0];
        d->files = false;
        if (v[1] & 1u) {
            // More than three types: they are in a property of the source.
            xcb_get_property_reply_t *r = xcb_get_property_reply(
                c, xcb_get_property(c, 0, d->source, d->types, XCB_ATOM_ATOM, 0u, 256u), NULL);
            if (r && r->format == 32) {
                const xcb_atom_t *a = xcb_get_property_value(r);
                for (int i = 0; i < xcb_get_property_value_length(r) / 4; i++) if (a[i] == d->mime) d->files = true;
            }
            free(r);
        } else {
            for (int i = 2; i < 5; i++) if (v[i] == d->mime) d->files = true;
        }
    } else if (!d->source || v[0] != d->source) {
        return;
    } else if (m->type == d->position) {
        br_drop_hover(d->files);
        br_xdnd_answer(c, d->status, d->files ? 1u : 0u, d->files ? d->copy : XCB_ATOM_NONE);
    } else if (m->type == d->leave) {
        br_xdnd_end();
    } else if (m->type == d->drop) {
        br_drop_hover(0);
        if (d->files) {
            xcb_convert_selection(c, d->window, d->selection, d->mime, d->prop, (xcb_timestamp_t)v[2]);
            xcb_flush(c);
        } else {
            br_xdnd_answer(c, d->finished, 0u, XCB_ATOM_NONE);
            br_xdnd_end();
        }
    }
}

// The dropped list has arrived. Says whether this notice was ours.
static bool br_xdnd_selection(xcb_connection_t *c, const xcb_selection_notify_event_t *n) {
    BrXdnd *d = &br_xdnd;
    if (!d->window || n->requestor != d->window || n->selection != d->selection) return false;
    bool taken = false;
    if (n->property != XCB_ATOM_NONE) {
        xcb_get_property_reply_t *r = xcb_get_property_reply(
            c, xcb_get_property(c, 1, d->window, n->property, XCB_GET_PROPERTY_TYPE_ANY, 0u, BR_DROP_MOST / 4u), NULL);
        // A list that comes in pieces (INCR) has another format and is not read: no file list is that long.
        if (r && r->format == 8 && r->bytes_after == 0u) {
            br_drop_files((const char *)xcb_get_property_value(r), (size_t)xcb_get_property_value_length(r));
            taken = true;
        }
        free(r);
    }
    if (d->source) br_xdnd_answer(c, d->finished, taken ? 1u : 0u, taken ? d->copy : XCB_ATOM_NONE);
    br_xdnd_end();
    return true;
}
