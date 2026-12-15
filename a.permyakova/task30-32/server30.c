#include "common.h"

int main(void)
{
    int listen_fd = open_socket(1);
    int client_fd;

    do {
        client_fd = accept(listen_fd, NULL, NULL);
    } while (client_fd == -1 && errno == EINTR);

    if (client_fd == -1)
        fail("accept");

    close(listen_fd);

    char *buf = new_buffer();
    ssize_t n;

    while ((n = read_upper(client_fd, buf)) > 0)
        write_all(STDOUT_FILENO, buf, (size_t)n);

    if (n == -1)
        perror("read client");

    free(buf);
    close(client_fd);
    unlink(SOCKET_PATH);

    return n == -1 ? EXIT_FAILURE : EXIT_SUCCESS;
}
