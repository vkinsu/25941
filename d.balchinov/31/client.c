#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>

#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <limits.h>
#include <assert.h>

int main() {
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

    int n;
    char text[1024];
    while ((n = read(STDIN_FILENO, text, 1024)) > 0) {
        n = write(sock_fd, text, n);
    }

    close(sock_fd);

    return 0;
}