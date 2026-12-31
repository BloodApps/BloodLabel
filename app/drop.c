// Files dragged onto the window. `ui`, with our patch, calls `br_drop_hover` and `br_drop_files`
// from the loop of the window on Linux; the app takes what is there after each wait. All of it runs
// on the thread of the window.
#include <stddef.h>
#include <stdint.h>
#include <string.h>

#define LIST_MOST (1u << 20)

static uint8_t list[LIST_MOST];
static size_t waiting;
static uint8_t over;

void br_drop_hover(int now) { over = now != 0; }

// `uris` is a `text/uri-list`. A list that does not fit is dropped whole, and no half address is read.
void br_drop_files(const char *uris, size_t len) {
    over = 0;
    if (!uris || len > LIST_MOST) return;
    memcpy(list, uris, len);
    waiting = len;
}

// How long the dropped list is that waits.
int64_t bl_drop_waiting(void) { return (int64_t)waiting; }

// The dropped list, once: its length, or 0 when there is none.
int64_t bl_drop_take(uint8_t *out, int64_t cap) {
    size_t len = waiting;
    waiting = 0;
    if (cap < 0 || len > (size_t)cap) return 0;
    memcpy(out, list, len);
    return (int64_t)len;
}

uint8_t bl_drop_over(void) { return over; }
