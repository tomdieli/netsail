#include "netsail/protocol.h"

#include <assert.h>
#include <errno.h>
#include <string.h>
#include <sys/socket.h>
#include <unistd.h>

int main(void)
{
    int sockets[2];
    char received[16];
    uint32_t length = 0;

    assert(socketpair(AF_UNIX, SOCK_STREAM, 0, sockets) == 0);
    assert(netsail_write_frame(sockets[0], "hello", 5) == 1);
    assert(netsail_read_frame(sockets[1], received, sizeof(received), &length) == 1);
    assert(length == 5);
    assert(memcmp(received, "hello", 5) == 0);

    assert(netsail_write_frame(sockets[0], NULL, 0) == 1);
    assert(netsail_read_frame(sockets[1], received, sizeof(received), &length) == 1);
    assert(length == 0);

    assert(shutdown(sockets[0], SHUT_WR) == 0);
    assert(netsail_read_frame(sockets[1], received, sizeof(received), &length) == 0);

    errno = 0;
    assert(netsail_write_frame(sockets[0], "x",
                               NETSAIL_MAX_FRAME_SIZE + 1U) == -1);
    assert(errno == EMSGSIZE);

    close(sockets[0]);
    close(sockets[1]);
    return 0;
}
