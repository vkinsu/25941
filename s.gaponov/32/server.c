#include <ctype.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/ioctl.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/un.h>
#include <unistd.h>
#ifdef __sun
#include <sys/filio.h>
#endif
#include <aio.h>
#include <errno.h>
#include <fcntl.h>
#include <string.h>

#define MAX_CLIENTS 16

static struct sockaddr_un addr;

struct client {
    int fd;
    struct aiocb req;
    unsigned char buf[1024];
};

static struct client clients[MAX_CLIENTS];

void cleanup(void) { unlink(addr.sun_path); }

void close_client(struct client *c) {
    close(c->fd);
    c->fd = -1;
}

void start_read(struct client *c) {
    memset(&c->req, 0, sizeof(c->req));

    c->req.aio_fildes = c->fd;
    c->req.aio_buf = c->buf;
    c->req.aio_nbytes = sizeof(c->buf);
    c->req.aio_sigevent.sigev_notify = SIGEV_SIGNAL;
    c->req.aio_sigevent.sigev_signo = SIGUSR1;

    if (aio_read(&c->req) == -1) {
        perror("aio_read");
        close_client(c);
    }
}

int main(void) {
    sigset_t mask;

    sigemptyset(&mask);
    sigaddset(&mask, SIGIO);
    sigaddset(&mask, SIGUSR1);
    sigaddset(&mask, SIGINT);
    sigaddset(&mask, SIGTERM);

    if (sigprocmask(SIG_BLOCK, &mask, NULL) == -1) {
        perror("sigprocmask");
        return 1;
    }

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

    if (listen(server, MAX_CLIENTS) == -1) {
        perror("listen");
        return 1;
    }

    int flags = fcntl(server, F_GETFL);
    int on = 1;

    if (flags == -1 || fcntl(server, F_SETFL, flags | O_NONBLOCK) == -1 ||
        fcntl(server, F_SETOWN, getpid()) == -1 ||
        ioctl(server, FIOASYNC, &on) == -1) {
        perror("async listener");
        return 1;
    }

    for (int i = 0; i < MAX_CLIENTS; i++) {
        clients[i].fd = -1;
    }

    while (1) {
        for (int i = 0; i < MAX_CLIENTS; i++) {
            struct client *c = &clients[i];

            if (c->fd == -1)
                continue;

            int err = aio_error(&c->req);

            if (err == EINPROGRESS)
                continue;

            ssize_t n = aio_return(&c->req);

            if (err != 0 || n <= 0) {
                if (err != 0) {
                    fprintf(stderr, "aio_read: %s\n", strerror(err));
                }

                close_client(c);
                continue;
            }

            for (ssize_t j = 0; j < n; j++) {
                c->buf[j] = toupper(c->buf[j]);
            }

            if (fwrite(c->buf, 1, n, stdout) != (size_t)n ||
                fflush(stdout) == EOF) {
                perror("stdout");
                return 1;
            }

            start_read(c);
        }

        while (1) {
            int fd = accept(server, NULL, NULL);

            if (fd == -1) {
                if (errno == EINTR)
                    continue;

                if (errno != EAGAIN && errno != EWOULDBLOCK) {
                    perror("accept");
                }

                break;
            }

            int i;

            for (i = 0; i < MAX_CLIENTS && clients[i].fd != -1; i++) {
            }

            if (i == MAX_CLIENTS) {
                close(fd);
                continue;
            }

            flags = fcntl(fd, F_GETFL);

            if (flags == -1 ||
                fcntl(fd, F_SETFL, flags & ~(O_NONBLOCK | O_NDELAY)) == -1) {
                perror("fcntl");
                close(fd);
                continue;
            }

            clients[i].fd = fd;
            start_read(&clients[i]);
        }

        siginfo_t info;
        int sig = sigwaitinfo(&mask, &info);

        if (sig == SIGINT || sig == SIGTERM)
            break;

        if (sig == -1 && errno != EINTR) {
            perror("sigwaitinfo");
            return 1;
        }
    }

    close(server);
    return 0;
}