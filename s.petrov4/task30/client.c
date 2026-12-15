#define _POSIX_C_SOURCE 200112L
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <termios.h>
#include <poll.h>
#include <unistd.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <errno.h>

static struct termios original;
static volatile sig_atomic_t terminal_changed = 0;
static void restore(void) {
    if (terminal_changed) (void)tcsetattr(STDIN_FILENO, TCSANOW, &original);
}
static void stop(int number) { restore(); _exit(128 + number); }
static int write_all(int fd, const char *text, size_t length) {
    while (length > 0) {
        ssize_t count = write(fd, text, length);
        if (count < 0 && errno == EINTR) continue;
        if (count <= 0) { if (count == 0) errno = EIO; return -1; }
        text += count;
        length -= (size_t)count;
    }
    return 0;
}
int main(int argc, char *argv[]) {
    struct sockaddr_un address;
    struct termios settings;
    struct pollfd input = { STDIN_FILENO, POLLIN, 0 };
    char buffer[4096];
    unsigned char ch;
    size_t length = 0;
    ssize_t count;
    int fd = -1, result = 1, escape = 0, interactive = isatty(STDIN_FILENO);
    if (argc != 2 || argv[1][0] == '\0' || strlen(argv[1]) >= sizeof(address.sun_path)) {
        fprintf(stderr, "Usage: %s SOCKET_PATH\n", argv[0]); return 1;
    }
    memset(&address, 0, sizeof(address)); address.sun_family = AF_UNIX;
    strcpy(address.sun_path, argv[1]);
    signal(SIGPIPE, SIG_IGN);
    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd == -1 || connect(fd, (struct sockaddr *)&address, sizeof(address)) == -1) goto error;
    if (interactive) {
        if (tcgetattr(STDIN_FILENO, &original) == -1) goto error;
        if (atexit(restore) != 0) { errno = ENOMEM; goto error; }
        signal(SIGINT, stop); signal(SIGTERM, stop); signal(SIGHUP, stop); signal(SIGQUIT, stop);
        settings = original;
        settings.c_lflag &= ~(ICANON | ECHO | ECHONL | IEXTEN);
        settings.c_cc[VMIN] = 1; settings.c_cc[VTIME] = 0;
        terminal_changed = 1;
        if (tcsetattr(STDIN_FILENO, TCSANOW, &settings) == -1) goto error;
    }
    while (!interactive && (count = read(STDIN_FILENO, buffer, sizeof(buffer))) != 0) {
        if (count < 0) { if (errno == EINTR) continue; goto error; }
        if (write_all(fd, buffer, (size_t)count) == -1) goto error;
    }
    while (interactive) {
        if (escape) {
            count = poll(&input, 1, 100);
            if (count < 0) { if (errno == EINTR) continue; goto error; }
            if (count == 0) { escape = 0; continue; }
        }
        count = read(STDIN_FILENO, &ch, 1);
        if (count < 0) { if (errno == EINTR) continue; goto error; }
        if (count == 0) break;
        /* Полностью пропускаем ESC-последовательности стрелок. */
        if (escape == 1) { escape = (ch == '[' || ch == 'O') ? 2 : 0; if (escape) continue; }
        else if (escape == 2) {
            if (ch >= 0x20 && ch <= 0x3f) continue;
            escape = 0;
            if (ch >= 0x40 && ch <= 0x7e) continue;
        }
        if (ch == 27) { escape = 1; continue; }
        if (ch == original.c_cc[VERASE] || ch == 8 || ch == 127) {
            if (length > 0) { --length; if (write_all(STDOUT_FILENO, "\b \b", 3) == -1) goto error; }
            continue;
        }
        /* Разрешены Enter и печатные ASCII; Ctrl-D отправляет остаток. */
        if (ch == original.c_cc[VEOF]) { if (length == 0) break; }
        else if (ch == '\n' || (ch >= 32 && ch <= 126 && length < sizeof(buffer) - 1)) {
            buffer[length++] = (char)ch;
            if (write_all(STDOUT_FILENO, (const char *)&ch, 1) == -1) goto error;
        } else continue;
        if (ch == '\n' || ch == original.c_cc[VEOF]) {
            if (write_all(fd, buffer, length) == -1) goto error;
            length = 0;
        }
    }
    result = 0; goto cleanup;
error:
    perror("client");
cleanup:
    restore(); terminal_changed = 0;
    if (fd != -1) close(fd);
    return result;
}
