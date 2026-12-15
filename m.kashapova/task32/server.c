#define __EXTENSIONS__

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/filio.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/sockio.h>
#include <sys/un.h>
#include <unistd.h>

#define SOCKET_PATH "/tmp/kashapova32.sock"
#define MAX_CLIENTS 16

static volatile sig_atomic_t io_ready = 0;
static volatile sig_atomic_t stop_flag = 0;

static void on_sigio(int sig)
{
    (void)sig;
    io_ready = 1;
}

static void on_stop(int sig)
{
    (void)sig;
    stop_flag = 1;
}

static int enable_async_io(int fd)
{
    pid_t pid = getpid();
    if (ioctl(fd, SIOCSPGRP, &pid) == -1 && fcntl(fd, F_SETOWN, pid) == -1) {
        return -1;
    }

    int flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        return -1;
    }

    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1) {
        return -1;
    }

    int async_on = 1;
    if (ioctl(fd, FIOASYNC, &async_on) == -1) {
        return -1;
    }

    return 0;
}

int main(void)
{
    sigset_t block_mask, empty_mask;
    sigemptyset(&block_mask);
    sigaddset(&block_mask, SIGIO);
    sigemptyset(&empty_mask);

    if (sigprocmask(SIG_BLOCK, &block_mask, NULL) == -1) {
        perror("sigprocmask");
        return EXIT_FAILURE;
    }

    struct sigaction sa_io = {0};
    sa_io.sa_handler = on_sigio;
    sigemptyset(&sa_io.sa_mask);

    struct sigaction sa_stop = {0};
    sa_stop.sa_handler = on_stop;
    sigemptyset(&sa_stop.sa_mask);

    if (sigaction(SIGIO, &sa_io, NULL) == -1 ||
        sigaction(SIGINT, &sa_stop, NULL) == -1 ||
        sigaction(SIGTERM, &sa_stop, NULL) == -1) {
        perror("sigaction");
        return EXIT_FAILURE;
    }

    int listener = socket(AF_UNIX, SOCK_STREAM, 0);
    if (listener == -1) {
        perror("socket");
        return EXIT_FAILURE;
    }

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

    if (listen(listener, MAX_CLIENTS) == -1) {
        perror("listen");
        close(listener);
        unlink(SOCKET_PATH);
        return EXIT_FAILURE;
    }

    if (enable_async_io(listener) == -1) {
        perror("enable_async_io");
        close(listener);
        unlink(SOCKET_PATH);
        return EXIT_FAILURE;
    }

    int clients[MAX_CLIENTS];
    for (int i = 0; i < MAX_CLIENTS; ++i) {
        clients[i] = -1;
    }

    fprintf(stderr, "Сервер №32 готов\n");

    while (!stop_flag) {
        while (!io_ready && !stop_flag) {
            sigsuspend(&empty_mask);
        }

        if (stop_flag) {
            break;
        }

        io_ready = 0;

        for (;;) {
            int client_fd = accept(listener, NULL, NULL);
            if (client_fd == -1) {
                if (errno == EAGAIN || errno == EWOULDBLOCK) {
                    break;
                }
                if (errno == EINTR) {
                    continue;
                }
                perror("accept");
                break;
            }

            if (enable_async_io(client_fd) == -1) {
                perror("enable_async_io");
                close(client_fd);
                continue;
            }

            int slot = 0;
            while (slot < MAX_CLIENTS && clients[slot] != -1) {
                ++slot;
            }

            if (slot == MAX_CLIENTS) {
                fprintf(stderr, "Слишком много клиентов\n");
                close(client_fd);
            } else {
                clients[slot] = client_fd;
                fprintf(stderr, "Подключён клиент (fd=%d)\n", client_fd);
            }
        }

        int data_processed;
        do {
            data_processed = 0;

            for (int i = 0; i < MAX_CLIENTS; ++i) {
                int fd = clients[i];
                if (fd == -1) {
                    continue;
                }

                unsigned char buffer[64];
                ssize_t count = read(fd, buffer, sizeof(buffer));

                if (count > 0) {
                    data_processed = 1;
                    for (ssize_t j = 0; j < count; ++j) {
                        buffer[j] = (unsigned char)toupper(buffer[j]);
                    }

                    if (fwrite(buffer, 1, (size_t)count, stdout) != (size_t)count ||
                        fflush(stdout) == EOF) {
                        perror("stdout");
                        stop_flag = 1;
                        break;
                    }
                } else if (count == 0) {
                    close(fd);
                    clients[i] = -1;
                    fprintf(stderr, "Отключён клиент (fd=%d)\n", fd);
                } else {
                    if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
                        continue;
                    }
                    perror("read");
                    close(fd);
                    clients[i] = -1;
                }
            }
        } while (data_processed && !stop_flag);
    }

    for (int i = 0; i < MAX_CLIENTS; ++i) {
        if (clients[i] != -1) {
            close(clients[i]);
        }
    }
    close(listener);
    unlink(SOCKET_PATH);
    return EXIT_SUCCESS;
}

