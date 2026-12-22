#define _POSIX_C_SOURCE 200112L

#include <ctype.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCKET_PATH "/tmp/shadrin3111.sock"
#define MAX_CLIENTS 16

static void stop_server(int signal_number)
{
    (void)signal_number;
    unlink(SOCKET_PATH);
    _exit(EXIT_SUCCESS);
}

int main(void)
{
    int listener = socket(AF_UNIX, SOCK_STREAM, 0);
    if (listener == -1) {
        perror("socket");
        return EXIT_FAILURE;
    }

    /* Убираем залипший сокет от прошлого запуска. */
    unlink(SOCKET_PATH);

    struct sockaddr_un address = {
        .sun_family = AF_UNIX,
        .sun_path = SOCKET_PATH
    };

    if (bind(listener, (struct sockaddr *)&address, sizeof(address)) == -1) {
        perror("bind");
        close(listener);
        return EXIT_FAILURE;
    }

    struct sigaction action = {0};
    action.sa_handler = stop_server;
    sigemptyset(&action.sa_mask);

    if (sigaction(SIGINT, &action, NULL) == -1 ||
        sigaction(SIGTERM, &action, NULL) == -1 ||
        listen(listener, MAX_CLIENTS) == -1) {
        perror("server setup");
        close(listener);
        unlink(SOCKET_PATH);
        return EXIT_FAILURE;
    }

    struct pollfd sockets[MAX_CLIENTS + 1];
    sockets[0] = (struct pollfd){ .fd = listener, .events = POLLIN };

    for (int i = 1; i <= MAX_CLIENTS; ++i) {
        sockets[i] = (struct pollfd){ .fd = -1, .events = POLLIN };
    }

    fprintf(stderr, "Сервер №31 готов\n");

    for (;;) {
        if (poll(sockets, MAX_CLIENTS + 1, -1) == -1) {
            if (errno == EINTR) {
                continue;
            }
            perror("poll");
            break;
        }

        if (sockets[0].revents & POLLIN) {
            int client = accept(listener, NULL, NULL);

            if (client == -1) {
                if (errno != EINTR) {
                    perror("accept");
                }
            } else {
                int slot = 1;
                while (slot <= MAX_CLIENTS && sockets[slot].fd != -1) {
                    ++slot;
                }

                if (slot > MAX_CLIENTS) {
                    fprintf(stderr, "Слишком много клиентов\n");
                    close(client);
                } else {
                    sockets[slot].fd = client;
                    fprintf(stderr, "Подключён клиент (fd=%d)\n", client);
                }
            }
        }

        for (int i = 1; i <= MAX_CLIENTS; ++i) {
            int client = sockets[i].fd;
            if (client == -1 ||
                !(sockets[i].revents & (POLLIN | POLLHUP | POLLERR))) {
                continue;
            }

            unsigned char buffer[2];
            ssize_t count = read(client, buffer, sizeof(buffer));

            if (count == -1 && errno == EINTR) {
                continue;
            }

            if (count <= 0) {
                if (count == -1) {
                    perror("read");
                }
                close(client);
                sockets[i].fd = -1;
                fprintf(stderr, "Отключён клиент (fd=%d)\n", client);
                continue;
            }

            for (ssize_t j = 0; j < count; ++j) {
                buffer[j] = (unsigned char)toupper(buffer[j]);
            }

            if (fwrite(buffer, 1, (size_t)count, stdout) != (size_t)count ||
                fflush(stdout) == EOF) {
                perror("stdout");
                close(listener);
                unlink(SOCKET_PATH);
                return EXIT_FAILURE;
            }
        }
    }

    close(listener);
    unlink(SOCKET_PATH);
    return EXIT_FAILURE;
}
