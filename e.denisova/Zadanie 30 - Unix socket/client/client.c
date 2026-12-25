#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define SOCKET_PATH "../server/socket"
#define INPUT_SIZE 1024

static int write_all(int fd, const char *data, size_t length)
{
    while (length > 0) {
        ssize_t written = write(fd, data, length);
        if (written < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (written == 0)
            return -1;
        data += written;
        length -= (size_t)written;
    }
    return 0;
}

int main(void)
{
    int fd;
    struct sockaddr_un address;
    char input[INPUT_SIZE];
    struct sigaction action;

    memset(&action, 0, sizeof(action));
    action.sa_handler = SIG_IGN;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGPIPE, &action, NULL) < 0) {
        perror("sigaction");
        return EXIT_FAILURE;
    }

    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        perror("socket");
        return EXIT_FAILURE;
    }

    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    if (strlen(SOCKET_PATH) >= sizeof(address.sun_path)) {
        fprintf(stderr, "Socket path is too long.\n");
        close(fd);
        return EXIT_FAILURE;
    }
    strcpy(address.sun_path, SOCKET_PATH);

    if (connect(fd, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("connect");
        close(fd);
        return EXIT_FAILURE;
    }

    printf("Enter text. Press Ctrl+D to finish.\n");
    while (fgets(input, sizeof(input), stdin) != NULL) {
        size_t length = strlen(input);
        if (length > 0 && input[length - 1] == '\n')
            --length;
        if (write_all(fd, input, length) < 0 ||
            write_all(fd, "\0", 1) < 0) {
            perror("write");
            close(fd);
            return EXIT_FAILURE;
        }
    }

    if (ferror(stdin)) {
        perror("stdin");
        close(fd);
        return EXIT_FAILURE;
    }
    if (shutdown(fd, SHUT_WR) < 0) {
        perror("shutdown");
        close(fd);
        return EXIT_FAILURE;
    }
    if (close(fd) < 0) {
        perror("close");
        return EXIT_FAILURE;
    }
    return EXIT_SUCCESS;
}
