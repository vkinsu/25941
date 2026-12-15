#define _POSIX_C_SOURCE 200112L

#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <time.h>
#include <unistd.h>

#define SOCKET_PATH "/tmp/kashapova32.sock"
#define CHUNK_SIZE 2

static int send_all(int socket_fd, const unsigned char *data, size_t count)
{
    while (count > 0) {
        ssize_t sent = write(socket_fd, data, count);

        if (sent == -1 && errno == EINTR) {
            continue;
        }
        if (sent == -1) {
            return -1;
        }
        if (sent == 0) {
            errno = EIO;
            return -1;
        }

        data += sent;
        count -= (size_t)sent;
    }

    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 2) {
        fprintf(stderr, "Использование: %s [файл]\n", argv[0]);
        return EXIT_FAILURE;
    }

    int input = STDIN_FILENO;
    const char *name = "stdin";

    if (argc == 2) {
        name = argv[1];
        input = open(name, O_RDONLY);
        if (input == -1) {
            perror(name);
            return EXIT_FAILURE;
        }
    }

    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("signal");
        return EXIT_FAILURE;
    }

    srand((unsigned int)(getpid() ^ time(NULL)));

    int socket_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (socket_fd == -1) {
        perror("socket");
        return EXIT_FAILURE;
    }

    struct sockaddr_un address = {
        .sun_family = AF_UNIX,
        .sun_path = SOCKET_PATH
    };

    struct timespec start, finish;
    int timing = clock_gettime(CLOCK_MONOTONIC, &start) == 0;

    if (connect(socket_fd, (struct sockaddr *)&address, sizeof(address)) == -1) {
        perror("connect");
        return EXIT_FAILURE;
    }

    unsigned char buffer[CHUNK_SIZE];
    int status = EXIT_SUCCESS;

    for (;;) {
        ssize_t count = read(input, buffer, sizeof(buffer));

        if (count == -1 && errno == EINTR) {
            continue;
        }
        if (count == -1) {
            perror(name);
            status = EXIT_FAILURE;
            break;
        }
        if (count == 0) {
            break;
        }

        if (send_all(socket_fd, buffer, (size_t)count) == -1) {
            perror("write");
            status = EXIT_FAILURE;
            break;
        }

        long delay_ms = 1 + (rand() % 15);
        struct timespec pause = { .tv_sec = 0, .tv_nsec = delay_ms * 1000000L };
        nanosleep(&pause, NULL);
    }

    close(socket_fd);
    if (argc == 2) {
        close(input);
    }

    if (status == EXIT_SUCCESS && timing &&
        clock_gettime(CLOCK_MONOTONIC, &finish) == 0) {
        double seconds = (finish.tv_sec - start.tv_sec) +
                         (finish.tv_nsec - start.tv_nsec) / 1e9;
        fprintf(stderr, "[клиент %s] время: %.6f сек\n", name, seconds);
    }

    return status;
}

