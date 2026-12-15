#ifndef COMMON_H
#define COMMON_H

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>
#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define MAX_CLIENTS 32
#define CHUNK_SIZE 4096
#define SOCKET_PATH "./uppercase.sock"

static inline void fail(const char *message)
{
    perror(message);
    exit(EXIT_FAILURE);
}

static inline char *new_buffer(void)
{
    char *buf = malloc(CHUNK_SIZE);
    if (buf == NULL)
        fail("malloc");

    return buf;
}

static inline int open_socket(int is_server)
{
    struct sockaddr_un address = {0};
    address.sun_family = AF_UNIX;
    strcpy(address.sun_path, SOCKET_PATH);

    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd == -1)
        fail("socket");

    if (is_server) {
        if (bind(fd, (struct sockaddr *)&address, sizeof(address)) == -1)
            fail("bind");

        if (listen(fd, MAX_CLIENTS) == -1)
            fail("listen");
    } else {
        if (connect(fd, (struct sockaddr *)&address, sizeof(address)) == -1)
            fail("connect");
    }

    return fd;
}

static inline void write_all(int fd, const char *buf, size_t size)
{
    while (size > 0) {
        ssize_t n = write(fd, buf, size);

        if (n == -1 && errno == EINTR)
            continue;

        if (n <= 0)
            fail("write");

        buf += n;
        size -= (size_t)n;
    }
}

static inline ssize_t read_upper(int fd, char *buf)
{
    ssize_t n;

    do {
        n = read(fd, buf, CHUNK_SIZE);
    } while (n == -1 && errno == EINTR);

    for (ssize_t i = 0; i < n; ++i)
        buf[i] = (char)toupper((unsigned char)buf[i]);

    return n;
}

#endif
