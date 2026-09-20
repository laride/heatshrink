#include <assert.h>
#include <errno.h>
#include <unistd.h>
#include <string.h>
static unsigned char captured[64];
static size_t captured_size;
static unsigned calls;
static ssize_t short_write(int fd, const void *buf, size_t size) {
    (void)fd;
    if (++calls == 1) { errno = EINTR; return -1; }
    if (size > 3) size = 3;
    assert(captured_size + size <= sizeof(captured));
    memcpy(captured + captured_size, buf, size);
    captured_size += size;
    return (ssize_t)size;
}
#define write short_write
#define main heatshrink_cli_main
#include "../../heatshrink.c"
#undef main
#undef write

int main(void) {
    io_handle *io = calloc(1, sizeof(*io) + 16);
    assert(io);
    io->fd = -2; /* No real descriptor is needed by the mock writer. */
    io->mode = IO_WRITE;
    io->size = 16;
    uint8_t input[32];
    for (unsigned i = 0; i < sizeof(input); ++i) input[i] = (uint8_t)i;
    /* Skip EINTR first to reproduce the original short-write overflow. */
    calls = 1;
    assert(handle_sink(io, 16, input) == 16);
    assert(handle_sink(io, 16, input + 16) == 16);
    calls = 0; /* Closing must retry EINTR and drain every short write. */
    handle_close(io);
    assert(captured_size == sizeof(input));
    assert(memcmp(captured, input, sizeof(input)) == 0);
    assert(io->total == sizeof(input));
    free(io);
    puts("CLI short writes and EINTR passed");
}
