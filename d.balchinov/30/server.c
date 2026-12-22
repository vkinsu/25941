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
#include <assert.h>

#define BUFFER_SIZE 1024
#define MAX_CLIENTS 64

int main() {
    FILE *path_in = fopen("path", "r");
    char SOCKET_PATH[PATH_MAX];
    fscanf(path_in, "%s", SOCKET_PATH);
    fclose(path_in);

    int server_fd, client_fd;
    struct sockaddr_un addr;
    socklen_t addr_len;
    char buffer[BUFFER_SIZE];
    ssize_t n;
    size_t i;

    assert((server_fd = socket(AF_UNIX, SOCK_STREAM, 0)) != -1);

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strcpy(addr.sun_path, SOCKET_PATH);


    if (unlink(SOCKET_PATH) == -1 && errno != ENOENT) {
        perror("unlink");
        close(server_fd);
        return 1;
    }

    addr_len = sizeof(addr.sun_family) + strlen(addr.sun_path);

    if (bind(server_fd, (struct sockaddr *)&addr, addr_len) == -1) {
        perror("bind");
        close(server_fd);
        return 1;
    }

    if (listen(server_fd, 1) == -1) {
        perror("listen");
        close(server_fd);
        unlink(SOCKET_PATH);
        return 1;
    }

    printf("Waiting for client...\n");

    client_fd = accept(server_fd, NULL, NULL);
    if (client_fd == -1) {
        perror("accept");
        close(server_fd);
        unlink(SOCKET_PATH);
        return 1;
    }

    printf("Client connected.\n");

    close(server_fd);

    while ((n = read(client_fd, buffer, sizeof(buffer))) > 0) {

        for (i = 0; i < (size_t)n; i++)
            buffer[i] = (char)toupper((unsigned char)buffer[i]);

        if (write(STDOUT_FILENO, buffer, (size_t)n) == -1) {
            perror("write error");
            return 1;
        }
        // write(STDOUT_FILENO, "\n", 1);
    }

    close(client_fd);
    unlink(SOCKET_PATH);

    return 0;
}
