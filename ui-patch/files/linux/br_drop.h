// Files dragged onto the window, on Wayland and on X11 (XDND). Only lists of addresses
// (`text/uri-list`) are taken. The app that wants them defines the two functions below; without them
// nothing is accepted.
#pragma once
#include <stddef.h>

#define BR_DROP_MIME "text/uri-list"
// The longest list that is handed over. A longer one is dropped whole.
#define BR_DROP_MOST (1u << 20)

extern void br_drop_hover(int over) __attribute__((weak));
extern void br_drop_files(const char *uris, size_t len) __attribute__((weak));

static inline bool br_drop_wanted(void) { return br_drop_hover != NULL && br_drop_files != NULL; }
