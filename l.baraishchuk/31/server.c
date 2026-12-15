#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <poll.h>
#include <errno.h>

#define MAX_CLIENTS 32

static const char *path = NULL;

void fail(const char *msg)
{
    perror(msg);
    if (path != NULL)
        unlink(path);
    exit(1);
}

void stop_server(int sig)
{
    (void)sig;
    unlink(path);
    _exit(0);
}

int main(int argc, char *argv[])
{
    struct sockaddr_un addr = {0};
    unsigned char buf[1024];
    struct pollfd fds[MAX_CLIENTS + 1];
    int server, client, i;
    ssize_t n, j;

    if (argc != 2 || argv[1][0] == '\0' ||
        strlen(argv[1]) >= sizeof(addr.sun_path)) {
        fprintf(stderr, "usage: %s socket_path\n", argv[0]);
        return 1;
    }

    addr.sun_family = AF_UNIX;
    strcpy(addr.sun_path, argv[1]);
    server = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server == -1)
        fail("socket");
    if (bind(server, (struct sockaddr *)&addr,
             sizeof(addr.sun_family) + strlen(addr.sun_path)) == -1)
        fail("bind");

    path = argv[1];
    if (signal(SIGINT, stop_server) == SIG_ERR ||
        signal(SIGTERM, stop_server) == SIG_ERR ||
        signal(SIGPIPE, SIG_IGN) == SIG_ERR)
        fail("signal");
    if (listen(server, MAX_CLIENTS) == -1)
        fail("listen");

    for (i = 0; i <= MAX_CLIENTS; i++) {
        fds[i].fd = -1;
        fds[i].events = POLLIN;
        fds[i].revents = 0;
    }
    fds[0].fd = server;

    while (1) {
        if (poll(fds, MAX_CLIENTS + 1, -1) == -1) {
            if (errno == EINTR)
                continue;
            fail("poll");
        }

        /* Read from the ready clients, one block per client. */
        for (i = 1; i <= MAX_CLIENTS; i++) {
            if (fds[i].fd == -1 || fds[i].revents == 0)
                continue;

            n = -1;
            if (fds[i].revents & (POLLIN | POLLHUP)) {
                n = read(fds[i].fd, buf, sizeof(buf));
                if (n == -1 && errno == EINTR)
                    continue;
                if (n == -1)
                    perror("read");
            }
            if (n <= 0) {
                close(fds[i].fd);
                fds[i].fd = -1;
                continue;
            }

            for (j = 0; j < n; j++)
                buf[j] = (unsigned char)toupper(buf[j]);
            if (fwrite(buf, 1, n, stdout) != (size_t)n ||
                fflush(stdout) == EOF)
                fail("output");
        }

        /* Accept a new client if the listening socket is ready. */
        if (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
            fprintf(stderr, "Listening socket error\n");
            unlink(path);
            return 1;
        }
        if (fds[0].revents & POLLIN) {
            client = accept(server, NULL, NULL);
            if (client == -1) {
                if (errno == EINTR || errno == ECONNABORTED)
                    continue;
                fail("accept");
            }

            for (i = 1; i <= MAX_CLIENTS; i++)
                if (fds[i].fd == -1)
                    break;
            if (i <= MAX_CLIENTS)
                fds[i].fd = client;
            else {
                fprintf(stderr, "Too many clients\n");
                close(client);
            }
        }
    }
}
