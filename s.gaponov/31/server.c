#include <poll.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/un.h>
#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>

enum { MAX_CLIENTS = 16 };
static struct sockaddr_un addr;
static int verbose;

static void fail(const char *what)
{
    perror(what);
    exit(1);
}

static int active_clients;
static struct timespec start_time;

static double elapsed_ms(void)
{
    struct timespec now;
    if (clock_gettime(CLOCK_MONOTONIC, &now) < 0)
        fail("clock_gettime");
    return (now.tv_sec - start_time.tv_sec) * 1000.0
         + (now.tv_nsec - start_time.tv_nsec) / 1000000.0;
}

static void close_client(int fd)
{
    close(fd);
    active_clients--;
    if (verbose && active_clients == 0)
        fprintf(stderr, "Total time: %.3f ms\n", elapsed_ms());
}

static void cleanup(void)
{
    unlink(addr.sun_path);
}

static void stop(int sig)
{
    (void)sig;
    cleanup();
    _exit(0);
}

static void nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL);
    if (flags == -1 || fcntl(fd, F_SETFL, flags | O_NONBLOCK) == -1)
        fail("fcntl");
}

static int listen_socket(void)
{
    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0)
        fail("socket");
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof addr.sun_path, "/tmp/nsu%d-%lu.sock",
             TASK, (unsigned long)getuid());
    umask(077);
    if (bind(fd, (struct sockaddr *)&addr, sizeof addr) < 0)
        fail("bind");

    atexit(cleanup);
    signal(SIGINT, stop);
    signal(SIGTERM, stop);
    signal(SIGPIPE, SIG_IGN);
    nonblocking(fd);
    if (listen(fd, MAX_CLIENTS) < 0)
        fail("listen");
    if (verbose)
        fprintf(stderr, "listening fd=%d\n", fd);
    return fd;
}

/* Читаем один блок. Возвращаем 0, если сейчас данных нет. */
static int read_one(int *fd)
{
    unsigned char buf[64];
    ssize_t n;
    do {
        n = read(*fd, buf, sizeof buf);
    } while (n < 0 && errno == EINTR);

    if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK))
        return 0;
    if (n < 0)
        perror("read");
    if (verbose)
        fprintf(stderr, "read fd=%d -> %ld\n",
                *fd, (long)n);
    if (n <= 0) {
        close_client(*fd);
        *fd = -1;
        return 1;
    }

    for (ssize_t i = 0; i < n; i++)
        buf[i] = toupper(buf[i]);
    if (fwrite(buf, 1, n, stdout) != (size_t)n || fflush(stdout) == EOF)
        fail("stdout");
    return 1;
}

static int accept_one(int listener)
{
    int fd = accept(listener, NULL, NULL);
    if (fd >= 0) {
        /* Начало отсчёта при первом подключении после простоя. */
        if (verbose && active_clients == 0) {
            if (clock_gettime(CLOCK_MONOTONIC, &start_time) < 0)
                fail("clock_gettime");
        }
        active_clients++;
        nonblocking(fd);
        if (verbose)
            fprintf(stderr, "accept -> fd=%d\n",
                    fd);
    } else if (errno != EAGAIN && errno != EWOULDBLOCK &&
               errno != ECONNABORTED && errno != EINTR) {
        fail("accept");
    }
    return fd;
}

int main(int argc, char **argv)
{
    verbose = argc == 2 && strcmp(argv[1], "-v") == 0;
    if (argc > 1 && !verbose) {
        fprintf(stderr, "Usage: ./server [-v]\n");
        return 1;
    }

    /* Нулевой элемент слушает подключения, остальные принимают текст. */
    struct pollfd fds[MAX_CLIENTS + 1];
    for (int i = 0; i <= MAX_CLIENTS; i++) {
        fds[i].fd = -1;
        fds[i].events = POLLIN;
    }
    fds[0].fd = listen_socket();

    for (;;) {
        int ready = poll(fds, MAX_CLIENTS + 1, -1);
        if (ready < 0) {
            if (errno == EINTR)
                continue;
            fail("poll");
        }
        if (verbose)
            fprintf(stderr, "poll -> %d ready\n", ready);

        if (fds[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
            fprintf(stderr, "Listener error\n");
            return 1;
        }
        if (fds[0].revents & POLLIN) {
            int fd = accept_one(fds[0].fd);
            if (fd >= 0) {
                int i = 1;
                while (i <= MAX_CLIENTS && fds[i].fd >= 0)
                    i++;
                if (i <= MAX_CLIENTS)
                    fds[i].fd = fd;
                else {
                    fprintf(stderr, "Too many clients\n");
                    close_client(fd);
                }
            }
        }

        /* Даже при POLLHUP в сокете ещё может оставаться текст. */
        for (int i = 1; i <= MAX_CLIENTS; i++) {
            if (fds[i].fd >= 0 && fds[i].revents)
                read_one(&fds[i].fd);
        }
    }
}
