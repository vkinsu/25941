#include <fcntl.h>
#include <signal.h>
#include <sys/file.h>
#include "common.h"

struct client {
    int fd;
    FILE *file;
};

static void on_sigio(int signo)
{
    (void)signo;
}

static int would_block(void)
{
    return errno == EAGAIN || errno == EWOULDBLOCK;
}

static void enable_async(int fd)
{
    int flags = fcntl(fd, F_GETFL);
    if (flags == -1)
        fail("fcntl F_GETFL");

    if (fcntl(fd, F_SETOWN, getpid()) == -1)
        fail("fcntl F_SETOWN");

    if (fcntl(fd, F_SETFL, flags | O_NONBLOCK | FASYNC) == -1)
        fail("fcntl F_SETFL");
}

static void print_file(FILE *file, char *buf)
{
    if (fseek(file, 0, SEEK_SET) != 0)
        fail("fseek");

    size_t n;
    while ((n = fread(buf, 1, CHUNK_SIZE, file)) > 0)
        write_all(STDOUT_FILENO, buf, n);

    if (ferror(file))
        fail("fread");
}

int main(void)
{
    struct client clients[MAX_CLIENTS];
    char *buf = new_buffer();

    for (int i = 0; i < MAX_CLIENTS; ++i)
        clients[i].fd = -1;

    struct sigaction action = {0};
    sigset_t blocked, wait_mask;

    sigemptyset(&blocked);
    sigaddset(&blocked, SIGIO);

    if (sigprocmask(SIG_BLOCK, &blocked, &wait_mask) == -1)
        fail("sigprocmask");

    sigdelset(&wait_mask, SIGIO);

    action.sa_handler = on_sigio;
    sigemptyset(&action.sa_mask);

    if (sigaction(SIGIO, &action, NULL) == -1)
        fail("sigaction");

    int listener = open_socket(1);
    enable_async(listener);

    for (;;) {
        int did_work = 0;
        int fd = accept(listener, NULL, NULL);

        if (fd >= 0) {
            int i = 0;
            while (i < MAX_CLIENTS && clients[i].fd != -1)
                ++i;

            if (i == MAX_CLIENTS) {
                close(fd);
            } else {
                clients[i].file = tmpfile();
                if (clients[i].file == NULL)
                    fail("tmpfile");

                clients[i].fd = fd;
                enable_async(fd);
            }

            did_work = 1;
        } else if (errno == EINTR || errno == ECONNABORTED) {
            continue;
        } else if (!would_block()) {
            fail("accept");
        }

        for (int i = 0; i < MAX_CLIENTS; ++i) {
            struct client *client = &clients[i];

            if (client->fd == -1)
                continue;

            ssize_t n = read_upper(client->fd, buf);

            if (n == -1 && would_block())
                continue;

            did_work = 1;

            if (n > 0) {
                size_t size = (size_t)n;
                if (fwrite(buf, 1, size, client->file) != size)
                    fail("fwrite");
            } else {
                if (n == 0)
                    print_file(client->file, buf);
                else
                    perror("read client");

                fclose(client->file);
                close(client->fd);
                client->fd = -1;
            }
        }

        if (!did_work)
            sigsuspend(&wait_mask);
    }
}
