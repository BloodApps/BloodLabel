// What the standard library of Blood asks for and Android 9, the oldest Android of this build, lacks.
#include <errno.h>
#include <stddef.h>
#include <sys/types.h>

// Android has copy_file_range from version 14 on, and older versions may end an app that asks the
// kernel for it directly. Answering "not there" makes Blood copy the bytes itself.
__attribute__((visibility("hidden")))
ssize_t copy_file_range(int fd_in, off64_t *off_in, int fd_out, off64_t *off_out, size_t len, unsigned flags) {
    (void)fd_in, (void)off_in, (void)fd_out, (void)off_out, (void)len, (void)flags;
    errno = ENOSYS;
    return -1;
}
