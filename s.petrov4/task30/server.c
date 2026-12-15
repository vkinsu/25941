#define _POSIX_C_SOURCE 200112L

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <unistd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>

static const char *socket_path;
static volatile sig_atomic_t path_owned = 0;

/* Удаляем созданное сервером имя сокета. */
static void cleanup(void)
{
    if (path_owned) {
        path_owned = 0;
        (void)unlink(socket_path);
    }
}

/* Завершение по Ctrl-C или SIGTERM. */
static void stop_server(int signo)
{
    if (path_owned) {
        (void)unlink(socket_path);
    }
    _exit(128 + signo);
}

/* Записываем весь буфер, учитывая частичные записи. */
static int write_all(int fd, const char *buffer, size_t length)
{
    ssize_t count;

    while (length > 0) {
        count = write(fd, buffer, length);
        if (count < 0 && errno == EINTR) {
            continue;
        }
        if (count <= 0) {
            if (count == 0) {
                errno = EIO;
            }
            return -1;
        }
        buffer += count;
        length -= (size_t)count;
    }
    return 0;
}

int main(int argc, char *argv[])
{
    struct sockaddr_un address;
    struct sigaction action;
    sigset_t stop_signals;
    sigset_t old_mask;
    mode_t old_umask;
    int listener;
    int client;
    int saved_errno;
    int failed = 0;
    char buffer[4096];
    ssize_t count;
    size_t i;

    if (argc != 2) {
        fprintf(stderr, "Usage: %s SOCKET_PATH\n", argv[0]);
        return 1;
    }
    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    if (argv[1][0] == '\0' ||
        strlen(argv[1]) >= sizeof(address.sun_path)) {
        fprintf(stderr, "Socket path is empty or too long\n");
        return 1;
    }
    strcpy(address.sun_path, argv[1]);
    socket_path = argv[1];
    if (atexit(cleanup) != 0) {
        fprintf(stderr, "Cannot register socket cleanup\n");
        return 1;
    }

    memset(&action, 0, sizeof(action));
    sigemptyset(&action.sa_mask);
    sigaddset(&action.sa_mask, SIGINT);
    sigaddset(&action.sa_mask, SIGTERM);
    action.sa_handler = stop_server;
    if (sigaction(SIGINT, &action, NULL) == -1 ||
        sigaction(SIGTERM, &action, NULL) == -1) {
        perror("sigaction");
        return 1;
    }
    action.sa_handler = SIG_IGN;
    if (sigaction(SIGPIPE, &action, NULL) == -1) {
        perror("sigaction SIGPIPE");
        return 1;
    }

    listener = socket(AF_UNIX, SOCK_STREAM, 0);
    if (listener == -1) {
        perror("socket");
        return 1;
    }

    /* Защищаем создание имени сокета от прерывания сигналом. */
    sigemptyset(&stop_signals);
    sigaddset(&stop_signals, SIGINT);
    sigaddset(&stop_signals, SIGTERM);
    if (sigprocmask(SIG_BLOCK, &stop_signals, &old_mask) == -1) {
        perror("sigprocmask");
        close(listener);
        return 1;
    }
    old_umask = umask(0077);
    if (bind(listener, (struct sockaddr *)&address,
             (socklen_t)sizeof(address)) == -1) {
        saved_errno = errno;
        umask(old_umask);
        (void)sigprocmask(SIG_SETMASK, &old_mask, NULL);
        errno = saved_errno;
        perror("bind");
        close(listener);
        return 1;
    }
    path_owned = 1;
    umask(old_umask);
    if (sigprocmask(SIG_SETMASK, &old_mask, NULL) == -1) {
        perror("sigprocmask");
        close(listener);
        return 1;
    }
    if (listen(listener, 5) == -1) {
        perror("listen");
        close(listener);
        return 1;
    }
    fprintf(stderr, "Listening on %s (one client)\n", socket_path);

    /* Принимаем одного клиента. */
    do {
        client = accept(listener, NULL, NULL);
    } while (client == -1 && errno == EINTR);
    if (client == -1) {
        perror("accept");
        close(listener);
        return 1;
    }
    close(listener);

    for (;;) {
        count = read(client, buffer, sizeof(buffer));
        if (count == -1 && errno == EINTR) {
            continue;
        }
        if (count == 0) {
            break;
        }
        if (count == -1) {
            perror("read socket");
            failed = 1;
            break;
        }
        for (i = 0; i < (size_t)count; ++i) {
            buffer[i] = (char)toupper((unsigned char)buffer[i]);
        }
        if (write_all(STDOUT_FILENO, buffer, (size_t)count) == -1) {
            perror("write stdout");
            failed = 1;
            break;
        }
    }
    if (close(client) == -1) {
        perror("close socket");
        failed = 1;
    }
    return failed;
}
