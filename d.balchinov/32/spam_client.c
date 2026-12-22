#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>

#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <assert.h>

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("Write argument as text");
    }

    FILE *path_in = fopen("path", "r");
    char SOCKET_PATH[PATH_MAX];
    fscanf(path_in, "%s", SOCKET_PATH);
    fclose(path_in);

    int sock_fd;
    struct sockaddr_un addr;
    socklen_t addr_len;

    sock_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    assert(sock_fd != -1);

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strcpy(addr.sun_path, SOCKET_PATH);

    addr_len = sizeof(addr.sun_family) + strlen(addr.sun_path);

    if (connect(sock_fd, (struct sockaddr *)&addr, addr_len) == -1) {
        perror("connect");
        close(sock_fd);
        return 1;
    }

    while (write(sock_fd, argv[1], strlen(argv[1])) > 0) {}

    close(sock_fd);

    return 0;
}