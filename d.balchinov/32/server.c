#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/file.h>

#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <fcntl.h>
#include <signal.h>

#define BUFFER_SIZE 1024
#define MAX_CLIENTS 64

static void sigio_handler(int signo)
{
    (void)signo;
}
int make_async(int fd)
{
    int flags;

    if (fcntl(fd, F_SETOWN, getpid()) == -1)
        return -1;

    flags = fcntl(fd, F_GETFL, 0);

    if (flags == -1)
        return -1;

    if (fcntl(fd, F_SETFL, flags | FNDELAY | FASYNC) == -1)
        return -1;

    return 0;
}

int main(void)
{
    FILE *path_in = fopen("path", "r");
    char SOCKET_PATH[PATH_MAX];

    if (path_in == NULL) {
        perror("fopen");
        return 1;
    }

    fscanf(path_in, "%s", SOCKET_PATH);

    fclose(path_in);

    int server_fd, client_fd;
    struct sockaddr_un addr;

    int clients[MAX_CLIENTS];
    size_t nclients = 0;
    size_t i, j;

    char buffer[BUFFER_SIZE];
    ssize_t n;

    sigset_t sigio_set;
    sigset_t oldmask;
    sigset_t waitmask;

    struct sigaction sa;

    sigemptyset(&sigio_set);
    sigaddset(&sigio_set, SIGIO);

    if (sigprocmask(SIG_BLOCK, &sigio_set, &oldmask) == -1) {
        perror("sigprocmask");
        return 1;
    }

    waitmask = oldmask;
    sigdelset(&waitmask, SIGIO);

    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = sigio_handler;
    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    if (sigaction(SIGIO, &sa, NULL) == -1) {
        perror("sigaction");
        return 1;
    }


    server_fd = socket(AF_UNIX, SOCK_STREAM, 0);

    if (server_fd == -1) {
        perror("socket");
        return 1;
    }

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;

    if (strlen(SOCKET_PATH) >= sizeof(addr.sun_path)) {
        fprintf(stderr, "Socket path is too long\n");
        close(server_fd);
        return 1;
    }

    strcpy(addr.sun_path, SOCKET_PATH);

    if (unlink(SOCKET_PATH) == -1 && errno != ENOENT) {
        perror("unlink");
        close(server_fd);
        return 1;
    }

    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("bind");
        close(server_fd);
        return 1;
    }

    if (listen(server_fd, MAX_CLIENTS) == -1) {
        perror("listen");
        close(server_fd);
        unlink(SOCKET_PATH);
        return 1;
    }


    if (make_async(server_fd) == -1) {
        perror("make_async server");
        close(server_fd);
        unlink(SOCKET_PATH);
        return 1;
    }

    printf("Server started\n");

    while (1) {

        int worked = 0;
        do {
            client_fd = accept(server_fd, NULL, NULL);
        } while (client_fd == -1 && errno == EINTR);

        if (client_fd != -1) {

            worked = 1;

            if (nclients < MAX_CLIENTS) {

                if (make_async(client_fd) == -1) {
                    perror("make_async client");
                    close(client_fd);
                }
                else {
                    clients[nclients++] = client_fd;
                }
            }
            else {
                close(client_fd);
            }
        }
        else if (errno != EAGAIN && errno != EWOULDBLOCK) {
            perror("accept");
            goto cleanup;
        }


        for (i = 0; i < nclients; ) {

            n = read(clients[i], buffer, sizeof(buffer));

            if (n > 0) {

                worked = 1;

                for (j = 0; j < (size_t)n; j++)
                    buffer[j] = (char)toupper(
                        (unsigned char)buffer[j]
                    );

                if (write(STDOUT_FILENO, buffer, (size_t)n) == -1) {
                    perror("write");
                    goto cleanup;
                }

                i++;
            }
            else if (n == 0) {

                /* Клиент отключился */

                close(clients[i]);

                clients[i] = clients[nclients - 1];
                nclients--;
                worked = 1;
            }
            else if (errno == EINTR) {
                continue;
            }
            else if (errno == EAGAIN || errno == EWOULDBLOCK) {
                i++;
            }
            else {

                perror("read");

                close(clients[i]);

                clients[i] = clients[nclients - 1];
                nclients--;
                worked = 1;
            }
        }

        /*
         * Если обработали данные или подключение,
         * сразу проверяем сокеты ещё раз.
         *
         * Если работы нет, ждём SIGIO.
         */

        if (!worked)
            sigsuspend(&waitmask);
    }

cleanup:

    for (i = 0; i < nclients; i++)
        close(clients[i]);

    close(server_fd);
    unlink(SOCKET_PATH);

    return 0;
}