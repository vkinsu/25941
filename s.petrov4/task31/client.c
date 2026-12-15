/* Клиент передает имя, название файла и затем все содержимое файла. */
#define _POSIX_C_SOURCE 200112L
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

static int write_all(int fd, const char *data, size_t length)
{
    ssize_t n;

    while (length > 0) {
        n = write(fd, data, length);
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n <= 0) {
            if (n == 0) {
                errno = EIO;
            }
            return -1;
        }
        data += n;
        length -= (size_t)n;
    }
    return 0;
}

/* Метки занимают одну строку протокола и не содержат разделителя '|'. */
static int valid_label(const char *text, size_t maximum)
{
    size_t i, length = strlen(text);

    if (length == 0 || length > maximum) {
        return 0;
    }
    for (i = 0; i < length; ++i) {
        if ((unsigned char)text[i] < 32 || (unsigned char)text[i] > 126 ||
            text[i] == '|') {
            return 0;
        }
    }
    return 1;
}

static int parse_delay(const char *text, long *milliseconds)
{
    char *end;

    errno = 0;
    *milliseconds = strtol(text, &end, 10);
    return errno == 0 && end != text && *end == '\0' &&
           *milliseconds >= 0 && *milliseconds <= 60000;
}

/* После сигнала досыпаем оставшееся время. */
static int sleep_ms(long milliseconds)
{
    struct timespec delay;

    delay.tv_sec = milliseconds / 1000;
    delay.tv_nsec = (milliseconds % 1000) * 1000000L;
    while (nanosleep(&delay, &delay) < 0) {
        if (errno != EINTR) {
            return -1;
        }
    }
    return 0;
}

static int send_file(int fd, int input, long pause_ms, size_t chunk_bytes)
{
    char buffer[1024];
    char *newline;
    ssize_t n;
    size_t offset, length;

    for (;;) {
        n = read(input, buffer, chunk_bytes != 0 ? chunk_bytes : sizeof(buffer));
        if (n < 0 && errno == EINTR) {
            continue;
        }
        if (n < 0) {
            perror("read file");
            return -1;
        }
        if (n == 0) {
            return 0;
        }
        /* В демонстрации передаем небольшие порции с паузой после каждой.
           Пауза находится в клиенте; сервер продолжает читать других. */
        if (chunk_bytes != 0) {
            if (write_all(fd, buffer, (size_t)n) < 0) {
                perror("write chunk");
                return -1;
            }
            if (pause_ms > 0 && sleep_ms(pause_ms) < 0) {
                perror("nanosleep");
                return -1;
            }
            continue;
        }
        /* Передаем все байты. Граница сообщения - только символ '\n'.
         * Длинная строка может занимать много read, отдельный буфер не нужен. */
        offset = 0;
        while (offset < (size_t)n) {
            newline = memchr(buffer + offset, '\n', (size_t)n - offset);
            length = newline != NULL ? (size_t)(newline - buffer) - offset + 1
                                     : (size_t)n - offset;
            if (write_all(fd, buffer + offset, length) < 0) {
                perror("write file");
                return -1;
            }
            offset += length;
            if (newline != NULL && pause_ms > 0 && sleep_ms(pause_ms) < 0) {
                perror("nanosleep");
                return -1;
            }
        }
    }
}

int main(int argc, char *argv[])
{
    struct sockaddr_un address;
    char metadata[98];
    const char *label;
    long pause_ms = 0, start_delay_ms = 0, chunk_bytes = 0;
    int input = -1, fd = -1, result = 1;
    size_t path_length;

    if (argc < 4 || argc > 7) {
        fprintf(stderr, "Usage: %s SOCKET_PATH NAME FILE [PAUSE_MS [START_DELAY_MS [CHUNK_BYTES]]]\n",
                argv[0]);
        return 1;
    }
    path_length = strlen(argv[1]);
    label = strrchr(argv[3], '/');
    label = strcmp(argv[3], "-") == 0 ? "stdin" : label ? label + 1 : argv[3];
    if (path_length == 0 || path_length >= sizeof(address.sun_path) ||
        !valid_label(argv[2], 31) || !valid_label(label, 63)) {
        fprintf(stderr, "Invalid socket path, name (1..31), or filename (1..63)\n");
        return 1;
    }
    if ((argc >= 5 && !parse_delay(argv[4], &pause_ms)) ||
        (argc >= 6 && !parse_delay(argv[5], &start_delay_ms))) {
        fprintf(stderr, "PAUSE_MS and START_DELAY_MS must be integers from 0 to 60000\n");
        return 1;
    }
    if (argc == 7 && (!parse_delay(argv[6], &chunk_bytes) ||
                      chunk_bytes < 1 || chunk_bytes > 1024)) {
        fprintf(stderr, "CHUNK_BYTES must be from 1 to 1024\n");
        return 1;
    }
    input = strcmp(argv[3], "-") == 0 ? STDIN_FILENO : open(argv[3], O_RDONLY);
    if (input < 0) {
        perror(argv[3]);
        return 1;
    }
    if (input == STDIN_FILENO && isatty(input)) {
        fprintf(stderr, "Redirect stdin from a file or pipe; terminal input is disabled\n");
        goto done;
    }
    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR) {
        perror("signal");
        goto done;
    }
    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd < 0) {
        perror("socket");
        goto done;
    }
    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    memcpy(address.sun_path, argv[1], path_length + 1);
    if (connect(fd, (struct sockaddr *)&address,
        (socklen_t)(offsetof(struct sockaddr_un, sun_path) + path_length + 1)) < 0) {
        perror("connect");
        goto done;
    }
    snprintf(metadata, sizeof(metadata), "%s\n%s\n", argv[2], label);
    if (write_all(fd, metadata, strlen(metadata)) < 0) {
        perror("write metadata");
        goto done;
    }
    /* Начальная задержка применяется один раз, отдельно от пауз между строками. */
    if (start_delay_ms > 0 && sleep_ms(start_delay_ms) < 0) {
        perror("nanosleep");
        goto done;
    }
    if (send_file(fd, input, pause_ms, (size_t)chunk_bytes) < 0) {
        goto done;
    }
    result = 0;
done:
    if (fd >= 0 && close(fd) < 0) {
        perror("close socket");
        result = 1;
    }
    if (input >= 0 && input != STDIN_FILENO && close(input) < 0) {
        perror("close file");
        result = 1;
    }
    return result;
}
