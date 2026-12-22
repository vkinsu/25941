#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <ctype.h>
#include <sys/wait.h>
#include <termios.h>
#include <signal.h>
#include <fcntl.h>
#include <errno.h>

static struct termios old;

void stop(int sig) {
    tcsetattr(STDIN_FILENO, TCSANOW, &old);
    _exit(128 + sig);
}

int send_all(int fd, const unsigned char *buf, size_t size) {
    while (size > 0) {
        ssize_t n = write(fd, buf, size);

        if (n == -1 && errno == EINTR) continue;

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
            if (c >= 0x20 && c <= 0x3f) continue;

            escape = 0;

            if (c >= 0x40 && c <= 0x7e) continue;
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

        if (c == 4 && length == 0) break;

        int finished = (c == 4);

        if (finished || c == '\r') {
            c = '\n';
        }

        if (!isprint(c) && c != '\n') continue;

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

        if (finished) break;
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

int file_input(int input, int output) {
    unsigned char buf[1024];
    ssize_t n;

    while ((n = read(input, buf, sizeof(buf))) > 0) {
        if (send_all(output, buf, n)) return 1;
    }

    if (n == -1) {
        perror("read");
        return 1;
    }

    return 0;
}

int main(int argc, char *argv[]) {
    if (argc > 2) {
        printf("Usage: %s [file]\n", argv[0]);
        return 1;
    }

    int input = STDIN_FILENO;

    if (argc == 2) {
        input = open(argv[1], O_RDONLY);

        if (input == -1) {
            perror("open");
            return 1;
        }
    }

    int fd[2];

    if (pipe(fd) == -1) {
        perror("pipe");
        if (input != STDIN_FILENO) close(input);
        return 1;
    }

    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        close(fd[0]);
        close(fd[1]);
        if (input != STDIN_FILENO) close(input);
        return 1;
    }

    if (pid == 0) {
        close(fd[1]);

        if (input != STDIN_FILENO) {
            close(input);
        }

        unsigned char buf[1024];
        ssize_t n;

        while ((n = read(fd[0], buf, sizeof(buf))) > 0) {
            for (ssize_t i = 0; i < n; i++) {
                buf[i] = toupper(buf[i]);
            }

            if (send_all(STDOUT_FILENO, buf, n)) {
                close(fd[0]);
                _exit(1);
            }
        }

        close(fd[0]);

        if (n == -1) {
            perror("read");
            _exit(1);
        }

        _exit(0);
    }

    close(fd[0]);
    signal(SIGPIPE, SIG_IGN);

    int result;

    if (argc == 1 && isatty(input)) {
        result = terminal_input(fd[1]);
    } else {
        result = file_input(input, fd[1]);
    }

    close(fd[1]);

    if (input != STDIN_FILENO) {
        close(input);
    }

    int status;

    if (waitpid(pid, &status, 0) == -1) {
        perror("waitpid");
        return 1;
    }

    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        return 1;
    }

    return result;
}