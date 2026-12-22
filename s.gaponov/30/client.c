#include <ctype.h>
#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/un.h>
#include <termios.h>
#include <unistd.h>

static struct termios old;

void stop(int sig) {
    tcsetattr(STDIN_FILENO, TCSANOW, &old);
    _exit(128 + sig);
}

int send_all(int fd, const unsigned char *buf, size_t size) {
    while (size > 0) {
        ssize_t n = write(fd, buf, size);

        if (n == -1 && errno == EINTR)
            continue;

        if (n <= 0) {
            perror("write");
            return 1;
        }

        buf += n;
        size -= n;
    }

    return 0;
}

int terminal_input(int fd) {
    struct termios mode;

    if (tcgetattr(STDIN_FILENO, &old) == -1) {
        perror("tcgetattr");
        return 1;
    }

    mode = old;
    mode.c_lflag &= ~(ICANON | ECHO | ECHONL | IEXTEN);
    mode.c_iflag &= ~IXON;
    mode.c_cc[VMIN] = 1;
    mode.c_cc[VTIME] = 0;

    signal(SIGINT, stop);
    signal(SIGTERM, stop);
    signal(SIGQUIT, stop);
    signal(SIGHUP, stop);

    if (tcsetattr(STDIN_FILENO, TCSANOW, &mode) == -1) {
        perror("tcsetattr");
        return 1;
    }

    size_t capacity = 256;
    size_t length = 0;
    unsigned char *line = malloc(capacity);

    if (line == NULL) {
        perror("malloc");
        tcsetattr(STDIN_FILENO, TCSANOW, &old);
        return 1;
    }

    unsigned char c;
    int escape = 0;
    int result = 0;
    ssize_t n;

    while ((n = read(STDIN_FILENO, &c, 1)) > 0) {
        if (escape == 1) {
            escape = 0;

            if (c == '[' || c == 'O') {
                escape = 2;
                continue;
            }

        } else if (escape == 2) {
            if (c >= 0x20 && c <= 0x3f)
                continue;

            escape = 0;

            if (c >= 0x40 && c <= 0x7e)
                continue;
        }

        if (c == 27) {
            escape = 1;
            continue;
        }

        if (c == old.c_cc[VERASE] || c == 127 || c == 8) {
            if (length > 0) {
                length--;
                printf("\b \b");
                fflush(stdout);
            }
            continue;
        }

        if (c == 4 && length == 0)
            break;

        int finished = (c == 4);

        if (finished || c == '\r')
            c = '\n';

        if (!isprint(c) && c != '\n' && c != '\t') {
            continue;
        }

        if (length == capacity) {
            unsigned char *tmp = realloc(line, capacity * 2);

            if (tmp == NULL) {
                perror("realloc");
                result = 1;
                break;
            }

            line = tmp;
            capacity *= 2;
        }

        line[length++] = c;

        putchar(c);
        fflush(stdout);

        if (c == '\n') {
            if (send_all(fd, line, length)) {
                result = 1;
                break;
            }

            length = 0;
        }

        if (finished)
            break;
    }

    if (n == -1) {
        perror("read");
        result = 1;
    }

    free(line);

    if (tcsetattr(STDIN_FILENO, TCSANOW, &old) == -1) {
        perror("tcsetattr");
        result = 1;
    }

    return result;
}

int main(void) {
    struct sockaddr_un addr = {0};

    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "/tmp/os%d-%lu.sock", TASK,
             (unsigned long)getuid());

    int fd;

    for (int attempt = 0;; attempt++) {
        fd = socket(AF_UNIX, SOCK_STREAM, 0);

        if (fd == -1) {
            perror("socket");
            return 1;
        }

        if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) == 0) {
            break;
        }

        int err = errno;
        close(fd);

        if (attempt == 2 || (err != ENOENT && err != ECONNREFUSED)) {
            errno = err;
            perror("connect");
            return 1;
        }

        sleep(1);
    }

    signal(SIGPIPE, SIG_IGN);

    int result = 0;

    if (isatty(STDIN_FILENO)) {
        result = terminal_input(fd);
    } else {
        unsigned char buf[1024];
        ssize_t n;

        while ((n = read(STDIN_FILENO, buf, sizeof(buf))) > 0) {
            if (send_all(fd, buf, n)) {
                result = 1;
                break;
            }
        }

        if (n == -1) {
            perror("read");
            result = 1;
        }
    }

    close(fd);
    return result;
}