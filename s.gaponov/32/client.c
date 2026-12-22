#include <time.h>
#include <stdlib.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <unistd.h>

/* write может отправить лишь часть прочитанного блока. */
static int send_all(int fd, const char *data, ssize_t left)
{
    while (left > 0) {
        ssize_t n = write(fd, data, left);
        if (n < 0 && errno == EINTR)
            continue;
        if (n <= 0) {
            if (n == 0)
                errno = EIO;
            return -1;
        }
        data += n;
        left -= n;
    }
    return 0;
}

int main(int argc, char **argv)
{
    if (argc > 2) {
        fprintf(stderr, "Usage: ./client [file]\n");
        return 1;
    }

    int input = argc == 2 ? open(argv[1], O_RDONLY) : STDIN_FILENO;
    if (input < 0) {
        perror(argv[1]);
        return 1;
    }

    struct sockaddr_un addr = {0};
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof addr.sun_path, "/tmp/nsu%d-%lu.sock",
             TASK, (unsigned long)getuid());

    int fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0 || connect(fd, (struct sockaddr *)&addr, sizeof addr) < 0) {
        perror(fd < 0 ? "socket" : "connect");
        return 1;
    }
    signal(SIGPIPE, SIG_IGN);

    char buf[4];
    int first = 1;
    srand((unsigned)getpid());
    for (;;) {
        ssize_t n = read(input, buf, sizeof buf);
        if (n == 0)
            break;
        if (n < 0 && errno == EINTR)
            continue;
        /* При передаче файла делаем паузу от 1 до 15 мс между блоками. */
        if (argc == 2 && n > 0 && !first) {
            long ms = 1 + rand() % 15;
            struct timespec delay = {0, ms * 1000000L};
            while (nanosleep(&delay, &delay) < 0) {
                if (errno != EINTR) {
                    perror("nanosleep");
                    return 1;
                }
            }
        }
        first = 0;
        if (n < 0 || send_all(fd, buf, n) < 0) {
            perror(n < 0 ? "read" : "write");
            return 1;
        }
    }

    close(fd);
    if (argc == 2)
        close(input);
    return 0;
}
