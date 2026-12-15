#ifndef NETSAIL_PROTOCOL_H
#define NETSAIL_PROTOCOL_H

#include <stddef.h>
#include <stdint.h>

enum {
    NETSAIL_PROTOCOL_VERSION = 6,
    NETSAIL_MAX_FRAME_SIZE = 65536
};

/*
 * Frames contain a 32-bit network-byte-order payload length followed by
 * opaque payload bytes. Returns 1 on success, 0 on clean end-of-stream, and
 * -1 on error. A connection should be closed after a framing error.
 */
int netsail_write_frame(int fd, const void *payload, uint32_t length);
int netsail_read_frame(int fd, void *payload, size_t capacity, uint32_t *length);

#endif
