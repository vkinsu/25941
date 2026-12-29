#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCK_PATH "/tmp/upper_socket.sock"
#define BUFSZ     1024

int main(void)
{
    int listen_fd, conn_fd;
    struct sockaddr_un addr;
    char buf[BUFSZ];
    ssize_t n;

    if ((listen_fd = socket(AF_UNIX, SOCK_STREAM, 0)) < 0) {
        perror("socket");
        exit(1);
    }

    unlink(SOCK_PATH);

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCK_PATH, sizeof(addr.sun_path) - 1);

    if (bind(listen_fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("bind");
        close(listen_fd);
        exit(1);
    }

    if (listen(listen_fd, 1) < 0) {
        perror("listen");
        close(listen_fd);
        unlink(SOCK_PATH);
        exit(1);
    }

    fprintf(stderr, "[server] waiting for client on %s ...\n", SOCK_PATH);

    if ((conn_fd = accept(listen_fd, NULL, NULL)) < 0) {
        perror("accept");
        close(listen_fd);
        unlink(SOCK_PATH);
        exit(1);
    }

    fprintf(stderr, "[server] client connected, reading...\n");

    while ((n = read(conn_fd, buf, sizeof(buf))) > 0) {
        for (ssize_t i = 0; i < n; i++)
            buf[i] = (char)toupper((unsigned char)buf[i]);
        if (write(STDOUT_FILENO, buf, (size_t)n) < 0) {
            perror("write stdout");
            break;
        }
    }
    if (n < 0)
        perror("read");

    close(conn_fd);
    close(listen_fd);
    unlink(SOCK_PATH);

    fprintf(stderr, "\n[server] connection closed, exiting.\n");
    return 0;
}
