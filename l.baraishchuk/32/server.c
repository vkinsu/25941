#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/file.h>

#define MAX_CLIENTS 32
#ifdef __sun
#define ASYNC_FLAG FASYNC
#else
#define ASYNC_FLAG O_ASYNC
#endif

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

/* SIGIO wakes sigsuspend; actual I/O is done in main. */
void on_io(int sig)
{
    (void)sig;
}

int set_async(int fd)
{
    int flags = fcntl(fd, F_GETFL);

    if (flags == -1 || fcntl(fd, F_SETOWN, getpid()) == -1)
        return -1;
    return fcntl(fd, F_SETFL, flags | O_NONBLOCK | ASYNC_FLAG);
}

int main(int argc, char *argv[])
{
    struct sockaddr_un addr = {0};
    unsigned char buf[1024];
    int fds[MAX_CLIENTS];
    int server, client, i, work;
    ssize_t n, j;
    sigset_t mask, oldmask;
    struct sigaction sa = {0};

    if (argc != 2 || argv[1][0] == '\0' ||
        strlen(argv[1]) >= sizeof(addr.sun_path)) {
        fprintf(stderr, "usage: %s socket_path\n", argv[0]);
        return 1;
    }

    /* Block SIGIO before enabling asynchronous sockets. */
    sigemptyset(&mask);
    sigaddset(&mask, SIGIO);
    if (sigprocmask(SIG_BLOCK, &mask, &oldmask) == -1)
        fail("sigprocmask");
    sigdelset(&oldmask, SIGIO);
    sa.sa_handler = on_io;
    sigemptyset(&sa.sa_mask);
    if (sigaction(SIGIO, &sa, NULL) == -1)
        fail("sigaction");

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
    if (set_async(server) == -1)
        fail("set_async listener");

    for (i = 0; i < MAX_CLIENTS; i++)
        fds[i] = -1;

    while (1) {
        work = 0;

        /* One block from each client, without blocking. */
        for (i = 0; i < MAX_CLIENTS; i++) {
            if (fds[i] == -1)
                continue;

            n = read(fds[i], buf, sizeof(buf));
            if (n == -1 && (errno == EAGAIN || errno == EWOULDBLOCK))
                continue;
            if (n == -1 && errno == EINTR) {
                work = 1;
                continue;
            }
            work = 1;
            if (n <= 0) {
                if (n == -1)
                    perror("read");
                close(fds[i]);
                fds[i] = -1;
                continue;
            }

            for (j = 0; j < n; j++)
                buf[j] = (unsigned char)toupper(buf[j]);
            if (fwrite(buf, 1, n, stdout) != (size_t)n ||
                fflush(stdout) == EOF)
                fail("output");
        }

        /* A new connection can also generate SIGIO. */
        client = accept(server, NULL, NULL);
        if (client == -1) {
            if (errno == EINTR || errno == ECONNABORTED)
                work = 1;
            else if (errno != EAGAIN && errno != EWOULDBLOCK)
                fail("accept");
        } else {
            work = 1;
            for (i = 0; i < MAX_CLIENTS; i++)
                if (fds[i] == -1)
                    break;
            if (i == MAX_CLIENTS) {
                fprintf(stderr, "Too many clients\n");
                close(client);
            } else if (set_async(client) == -1) {
                perror("set_async client");
                close(client);
            } else {
                fds[i] = client;
            }
        }

        /* Sleep only when all available work has been done. */
        if (!work)
            sigsuspend(&oldmask);
    }
}
