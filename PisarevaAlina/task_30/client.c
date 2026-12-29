#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCK_PATH "/tmp/upper_socket.sock"
#define BUFSZ     1024

int main(int argc, char *argv[])
{
    int fd;
    struct sockaddr_un addr;
    char buf[BUFSZ];
    ssize_t n;

    if ((fd = socket(AF_UNIX, SOCK_STREAM, 0)) < 0) {
        perror("socket");
        exit(1);
    }

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCK_PATH, sizeof(addr.sun_path) - 1);

    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) < 0) {
        perror("connect");
        close(fd);
        exit(1);
    }

    if (argc > 1) {
        for (int i = 1; i < argc; i++) {
            if (write(fd, argv[i], strlen(argv[i])) < 0) {
                perror("write");
                close(fd);
                exit(1);
            }
            if (i < argc - 1 && write(fd, " ", 1) < 0) {
                perror("write");
                close(fd);
                exit(1);
            }
        }
        write(fd, "\n", 1);
    } else {
        while ((n = read(STDIN_FILENO, buf, sizeof(buf))) > 0) {
            if (write(fd, buf, (size_t)n) < 0) {
                perror("write");
                close(fd);
                exit(1);
            }
        }
        if (n < 0) {
            perror("read stdin");
            close(fd);
            exit(1);
        }
    }

    close(fd);
    fprintf(stderr, "[client] done, exiting.\n");
    return 0;
}
