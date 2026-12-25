#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#define SOCKET_PATH "socket"
#define BUFFER_SIZE 4096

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

static int print_uppercase(int fd)
{
    char buffer[BUFFER_SIZE];
    ssize_t count;
    size_t i;
    int has_text = 0;

    for (;;) {
        count = read(fd, buffer, sizeof(buffer));
        if (count < 0) {
            if (errno == EINTR)
                continue;
            return -1;
        }
        if (count == 0)
            break;

        for (i = 0; i < (size_t)count; ++i) {
            unsigned char ch = (unsigned char)buffer[i];
            if (ch == '\0') {
                buffer[i] = '\n';
                has_text = 0;
            } else {
                buffer[i] = (char)toupper(ch);
                has_text = 1;
            }
        }
        if (write_all(STDOUT_FILENO, buffer, (size_t)count) < 0)
            return -1;
    }

    if (has_text && write_all(STDOUT_FILENO, "\n", 1) < 0)
        return -1;
    return 0;
}

int main(void)
{
    int listener = -1;
    int client = -1;
    struct sockaddr_un address;
    struct sigaction action;
    int result = EXIT_FAILURE;

    memset(&action, 0, sizeof(action));
    action.sa_handler = SIG_IGN;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGPIPE, &action, NULL) < 0) {
        perror("sigaction");
        return EXIT_FAILURE;
    }

    listener = socket(AF_UNIX, SOCK_STREAM, 0);
    if (listener < 0) {
        perror("socket");
        return EXIT_FAILURE;
    }

    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    strcpy(address.sun_path, SOCKET_PATH);
    (void)unlink(SOCKET_PATH);
    if (bind(listener, (struct sockaddr *)&address, sizeof(address)) < 0) {
        perror("bind");
        goto cleanup;
    }
    if (listen(listener, 1) < 0) {
        perror("listen");
        goto cleanup;
    }

    printf("Server is listening. Start one client in another terminal.\n");
    fflush(stdout);
    do {
        client = accept(listener, NULL, NULL);
    } while (client < 0 && errno == EINTR);
    if (client < 0) {
        perror("accept");
        goto cleanup;
    }

    if (print_uppercase(client) < 0) {
        perror("read or write");
        goto cleanup;
    }
    result = EXIT_SUCCESS;

cleanup:
    if (client >= 0)
        close(client);
    if (listener >= 0)
        close(listener);
    (void)unlink(SOCKET_PATH);
    return result;
}
