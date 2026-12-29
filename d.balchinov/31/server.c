#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>

#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <poll.h>

#define BUFFER_SIZE 1024
#define MAX_CLIENTS 64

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

    int server_fd;
    struct sockaddr_un addr;

    if ((server_fd = socket(AF_UNIX, SOCK_STREAM, 0)) == -1) {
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

    struct pollfd fds[MAX_CLIENTS + 1];

    fds[0].fd = server_fd;
    fds[0].events = POLLIN;
    fds[0].revents = 0;

    nfds_t nfds = 1;

    char buffer[BUFFER_SIZE];
    ssize_t n;
    size_t i;

    while (1) {

        if (poll(fds, nfds, -1) == -1) {
            if (errno == EINTR)
                continue;

            perror("poll");
            break;
        }


        if (fds[0].revents & POLLIN) {

            int client_fd = accept(server_fd, NULL, NULL);

            if (client_fd == -1) {
                if (errno == EINTR)
                    continue;

                perror("accept");
            }
            else {
                if (nfds < MAX_CLIENTS + 1) {

                    fds[nfds].fd = client_fd;
                    fds[nfds].events = POLLIN;
                    fds[nfds].revents = 0;

                    nfds++;
                }
                else {
                    close(client_fd);
                }
            }
        }

        for (i = 1; i < nfds; ) {

            int remove_client = 0;
            short events = fds[i].revents;

            if (events & (POLLIN | POLLHUP)) {

                n = read(fds[i].fd, buffer, sizeof(buffer));

                if (n > 0) {

                    size_t j;

                    for (j = 0; j < (size_t)n; j++)
                        buffer[j] = (char)toupper(
                            (unsigned char)buffer[j]
                        );

                    if (write(STDOUT_FILENO, buffer, (size_t)n) == -1) {
                        perror("write");
                        remove_client = 1;
                    }
                }
                else if (n == 0) {
                    remove_client = 1;
                }
                else if (errno != EINTR) {
                    perror("read");
                    remove_client = 1;
                }
            }

            if (events & (POLLERR | POLLNVAL))
                remove_client = 1;

            if (remove_client) {

                close(fds[i].fd);

                fds[i] = fds[nfds - 1];
                nfds--;

            }
            else {
                i++;
            }
        }
    }

    for (i = 1; i < nfds; i++)
        close(fds[i].fd);

    close(server_fd);
    unlink(SOCKET_PATH);

    return 0;
}