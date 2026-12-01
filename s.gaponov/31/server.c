#include <ctype.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/un.h>
#include <unistd.h>

#define MAX_CLIENTS 16

static struct sockaddr_un addr;

void cleanup(void) { unlink(addr.sun_path); }

void stop(int sig) {
    (void)sig;
    unlink(addr.sun_path);
    _exit(0);
}

int main(void) {
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "/tmp/os%d-%lu.sock", TASK,
             (unsigned long)getuid());

    int server = socket(AF_UNIX, SOCK_STREAM, 0);

    if (server == -1) {
        perror("socket");
        return 1;
    }

    umask(077);

    if (bind(server, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("bind");
        close(server);
        return 1;
    }

    atexit(cleanup);
    signal(SIGINT, stop);
    signal(SIGTERM, stop);

    if (listen(server, MAX_CLIENTS) == -1) {
        perror("listen");
        return 1;
    }

    struct pollfd fds[MAX_CLIENTS + 1];

    fds[0].fd = server;
    fds[0].events = POLLIN;

    for (int i = 1; i <= MAX_CLIENTS; i++) {
        fds[i].fd = -1;
        fds[i].events = POLLIN;
    }

    while (1) {
        if (poll(fds, MAX_CLIENTS + 1, -1) == -1) {
            if (errno == EINTR)
                continue;
            perror("poll");
            return 1;
        }

        if (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
            fprintf(stderr, "Listening socket error\n");
            return 1;
        }

        for (int i = 1; i <= MAX_CLIENTS; i++) {
            if (fds[i].fd == -1 || !fds[i].revents)
                continue;

            unsigned char buf[1024];
            ssize_t n = read(fds[i].fd, buf, sizeof(buf));

            if (n > 0) {
                for (ssize_t j = 0; j < n; j++) {
                    buf[j] = toupper(buf[j]);
                }

                if (fwrite(buf, 1, n, stdout) != (size_t)n ||
                    fflush(stdout) == EOF) {
                    perror("stdout");
                    return 1;
                }

            } else if (n == 0 || errno != EINTR) {
                if (n == -1)
                    perror("read");

                close(fds[i].fd);
                fds[i].fd = -1;
            }
        }

        if (fds[0].revents & POLLIN) {
            int client = accept(server, NULL, NULL);

            if (client == -1) {
                if (errno != EINTR)
                    perror("accept");
                continue;
            }

            int i;

            for (i = 1; i <= MAX_CLIENTS; i++) {
                if (fds[i].fd == -1) {
                    fds[i].fd = client;
                    break;
                }
            }

            if (i > MAX_CLIENTS)
                close(client);
        }
    }
}