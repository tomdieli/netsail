#include "netsail/protocol.h"

#include <errno.h>
#include <limits.h>
#include <sys/socket.h>
#include <arpa/inet.h>

static int write_all(int fd, const unsigned char *data, size_t length)
{
    while (length > 0) {
        ssize_t written = send(fd, data, length, 0);
        if (written < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (written == 0) {
            errno = EPIPE;
            return -1;
        }
        data += written;
        length -= (size_t)written;
    }
    return 0;
}

static int read_all(int fd, unsigned char *data, size_t length, int allow_eof)
{
    size_t received = 0;

    while (received < length) {
        ssize_t count = recv(fd, data + received, length - received, 0);
        if (count < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (count == 0) {
            if (allow_eof && received == 0)
                return 0;
            errno = EPROTO;
            return -1;
        }
        received += (size_t)count;
    }
    return 1;
}

int netsail_write_frame(int fd, const void *payload, uint32_t length)
{
    uint32_t wire_length;

    if (length > NETSAIL_MAX_FRAME_SIZE || (length > 0 && payload == NULL)) {
        errno = EMSGSIZE;
        return -1;
    }

    wire_length = htonl(length);
    if (write_all(fd, (const unsigned char *)&wire_length, sizeof(wire_length)) < 0)
        return -1;
    if (length > 0 &&
        write_all(fd, (const unsigned char *)payload, (size_t)length) < 0)
        return -1;
    return 1;
}

int netsail_read_frame(int fd, void *payload, size_t capacity, uint32_t *length)
{
    uint32_t wire_length;
    uint32_t frame_length;
    int result;

    if (length == NULL || (capacity > 0 && payload == NULL)) {
        errno = EINVAL;
        return -1;
    }

    result = read_all(fd, (unsigned char *)&wire_length, sizeof(wire_length), 1);
    if (result <= 0)
        return result;

    frame_length = ntohl(wire_length);
    if (frame_length > NETSAIL_MAX_FRAME_SIZE || (size_t)frame_length > capacity) {
        errno = EMSGSIZE;
        return -1;
    }

    if (frame_length > 0) {
        result = read_all(fd, (unsigned char *)payload, (size_t)frame_length, 0);
        if (result < 0)
            return -1;
    }

    *length = frame_length;
    return 1;
}
