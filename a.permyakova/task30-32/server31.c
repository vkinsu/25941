#include <poll.h>
#include "common.h"

int main(void)
{
    struct pollfd fds[MAX_CLIENTS + 1];
    char *buf = new_buffer();

    for (int i = 0; i <= MAX_CLIENTS; ++i) {
        fds[i].fd = -1;
        fds[i].events = POLLIN;
        fds[i].revents = 0;
    }

    fds[0].fd = open_socket(1);

    for (;;) {
        if (poll(fds, MAX_CLIENTS + 1, -1) == -1) {
            if (errno == EINTR)
                continue;
            fail("poll");
        }

        if (fds[0].revents & POLLIN) {
            int fd = accept(fds[0].fd, NULL, NULL);

            if (fd == -1) {
                if (errno == EINTR || errno == ECONNABORTED)
                    continue;
                fail("accept");
            }

            int i = 1;
            while (i <= MAX_CLIENTS && fds[i].fd != -1)
                ++i;

            if (i <= MAX_CLIENTS)
                fds[i].fd = fd;
            else
                close(fd);
        }

        for (int i = 1; i <= MAX_CLIENTS; ++i) {
            if (!(fds[i].revents & (POLLIN | POLLHUP | POLLERR)))
                continue;

            ssize_t n = read_upper(fds[i].fd, buf);

            if (n > 0) {
                write_all(STDOUT_FILENO, buf, (size_t)n);
            } else {
                if (n == -1)
                    perror("read client");

                close(fds[i].fd);
                fds[i].fd = -1;
            }
        }
    }
}
