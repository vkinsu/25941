#define _POSIX_C_SOURCE 200112L

#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/stat.h>
#include <sys/time.h>
#include <poll.h>
#include <unistd.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stddef.h>
#include <ctype.h>
#include <time.h>
#include <limits.h>
#include <errno.h>

#define MAX_CLIENTS 128
#define BLOCK_SIZE 4096

struct client {
    unsigned long id;
    char name[32];
    char file[64];
    int header_part;                 /* 0: имя, 1: файл, 2: данные */
    size_t header_length;
    unsigned long long received;
    unsigned long long messages;
    unsigned char *line;
    size_t line_length;
    size_t line_capacity;
    int hup_reported;
};

static volatile sig_atomic_t stopping = 0;
static volatile sig_atomic_t user_signal_seen = 0;
static int wake_pipe[2] = { -1, -1 };
static int output_failed = 0;

/* SIGUSR1 нужен для демонстрации настоящего EINTR из poll.
   Остальные сигналы будят poll через pipe и требуют завершения. */
static void handle_signal(int number)
{
    int saved_errno = errno;
    char byte = 0;
    if (number == SIGUSR1) {
        user_signal_seen = 1;
    } else {
        stopping = 1;
        if (wake_pipe[1] != -1) {
            (void)write(wake_pipe[1], &byte, 1);
        }
    }
    errno = saved_errno;
}

static int nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);
    return flags == -1 ? -1 : fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

/* Каждая строка таблицы получает время приема и текущий номер сообщения. */
static void row_prefix(const struct client *client, const char *event,
                       unsigned long long bytes)
{
    struct timeval now;
    struct tm *local;
    char time_text[16] = "??:??:??";
    long milliseconds = 0;
    if (gettimeofday(&now, NULL) == 0) {
        local = localtime(&now.tv_sec);
        if (local != NULL) {
            (void)strftime(time_text, sizeof(time_text), "%H:%M:%S", local);
        }
        milliseconds = now.tv_usec / 1000;
    }
    if (printf("%s.%03ld | %3lu | %-16s | %-20s | %-11s | %5llu | %7llu | ",
               time_text, milliseconds, client == NULL ? 0 : client->id,
               client == NULL || client->name[0] == '\0' ? "-" : client->name,
               client == NULL || client->file[0] == '\0' ? "-" : client->file,
               event, client == NULL ? 0 : client->messages, bytes) < 0) {
        output_failed = 1;
        stopping = 1;
    }
}

static void finish_row(void)
{
    if (putchar('\n') == EOF || fflush(stdout) == EOF) {
        output_failed = 1;
        stopping = 1;
    }
}

/* Таблица только дополняется. Переводы строк данных экранируются ниже. */
static void row(const struct client *client, const char *event,
                unsigned long long bytes, const char *text)
{
    row_prefix(client, event, bytes);
    if (fputs(text, stdout) == EOF) {
        output_failed = 1;
        stopping = 1;
    }
    finish_row();
}

static void flags_text(short flags, char *text)
{
    text[0] = '\0';
    if (flags & POLLIN)   strcat(text, "POLLIN+");
    if (flags & POLLHUP)  strcat(text, "POLLHUP+");
    if (flags & POLLERR)  strcat(text, "POLLERR+");
    if (flags & POLLNVAL) strcat(text, "POLLNVAL+");
    if (text[0] != '\0') {
        text[strlen(text) - 1] = '\0';
    } else {
        strcpy(text, "other");
    }
}

/* Одна DATA-строка соответствует целому сообщению, а не отдельному read.
   Выводим экранированные байты сразу, без второй большой копии сообщения. */
static void message_row(struct client *client)
{
    static const char hex[] = "0123456789ABCDEF";
    size_t i;
    ++client->messages;
    row_prefix(client, "DATA", (unsigned long long)client->line_length);
    for (i = 0; i < client->line_length && !output_failed; ++i) {
        unsigned char c = (unsigned char)toupper(client->line[i]);
        int written;
        if (c == '\n' || c == '\r' || c == '\t' || c == '\\') {
            written = printf("\\%c", c == '\n' ? 'n' : c == '\r' ? 'r' :
                             c == '\t' ? 't' : '\\');
        } else if (c >= 32 && c <= 126 && c != '|') {
            written = putchar(c);
        } else {
            written = printf("\\x%c%c", hex[c >> 4], hex[c & 15]);
        }
        if (written < 0) {
            output_failed = 1;
            stopping = 1;
        }
    }
    finish_row();
    client->line_length = 0;
}

/* Длина сообщения не ограничена константой. Буфер растет по мере чтения;
   проверка переполнения size_t выполняется до сложения и удвоения. */
static int append_bytes(struct client *client, const unsigned char *data,
                        size_t length)
{
    size_t needed;
    if (length > (size_t)-1 - client->line_length) {
        row(client, "ERROR", 0, "message size exceeds addressable memory");
        return -1;
    }
    needed = client->line_length + length;
    if (needed > client->line_capacity) {
        size_t capacity = client->line_capacity == 0 ? 256 : client->line_capacity;
        unsigned char *larger;
        while (capacity < needed) {
            capacity = capacity > (size_t)-1 / 2 ? needed : capacity * 2;
        }
        larger = realloc(client->line, capacity);
        if (larger == NULL) {
            row(client, "ERROR", 0, "not enough memory to buffer this message");
            return -1;
        }
        client->line = larger;
        client->line_capacity = capacity;
    }
    memcpy(client->line + client->line_length, data, length);
    client->line_length = needed;
    return 0;
}

/* Немедленно выводим каждую прочитанную порцию тела. Не ждем '\n'
   или EOF клиента, поэтому молчащий клиент не задерживает вывод других. */
static int body_bytes(struct client *client, const unsigned char *data,
                      size_t length)
{
    client->received += (unsigned long long)length;
    if (length == 0) return 0;
    if (append_bytes(client, data, length) == -1) return -1;
    message_row(client);
    return 0;
}

/* SOCK_STREAM может разбить заголовок на любые фрагменты или склеить его
   с данными. Состояние разбора поэтому хранится отдельно для клиента. */
static int consume(struct client *client, const unsigned char *data,
                   size_t length)
{
    size_t position = 0;
    while (position < length && client->header_part < 2) {
        unsigned char c = data[position++];
        char *field = client->header_part == 0 ? client->name : client->file;
        size_t limit = client->header_part == 0 ? 31 : 63;
        if (c == '\n') {
            if (client->header_length == 0) {
                row(client, "MALFORMED", 0, "empty metadata line");
                return -1;
            }
            field[client->header_length] = '\0';
            client->header_length = 0;
            ++client->header_part;
            if (client->header_part == 2) {
                row(client, "READY", 0, "IDENTIFIED: headers complete");
            }
        } else if (c < 32 || c > 126 || c == '|') {
            row(client, "MALFORMED", 0, "metadata must be printable ASCII without pipe characters");
            return -1;
        } else if (client->header_length == limit) {
            row(client, "MALFORMED", 0, "metadata line exceeds 31/63 byte limit");
            return -1;
        } else {
            field[client->header_length++] = (char)c;
        }
    }
    if (position < length) {
        return body_bytes(client, data + position, length - position);
    }
    return 0;
}

static void close_client(struct pollfd *descriptor, struct client *client)
{
    if (descriptor->fd != -1) (void)close(descriptor->fd);
    descriptor->fd = -1;
    descriptor->revents = 0;
    free(client->line);
    client->line = NULL;
    client->line_length = client->line_capacity = 0;
}

int main(int argc, char *argv[])
{
    struct sockaddr_un address;
    struct sigaction action;
    struct stat socket_info;
    struct pollfd descriptors[MAX_CLIENTS + 2];
    struct client clients[MAX_CLIENTS + 2];
    unsigned char buffer[BLOCK_SIZE];
    unsigned long next_id = 1;
    size_t path_length;
    int listener = -1, identity_known = 0, result = EXIT_FAILURE;
    int timeout = -1, i;

    if (argc < 2 || argc > 3) {
        fprintf(stderr, "Usage: %s socket_path [timeout_ms]\n", argv[0]);
        return EXIT_FAILURE;
    }
    if (argc == 3) {
        char *end;
        long value;
        errno = 0;
        value = strtol(argv[2], &end, 10);
        if (errno != 0 || *argv[2] == '\0' || *end != '\0' ||
            value < -1 || value == 0 || value > INT_MAX) {
            fprintf(stderr, "timeout_ms must be -1 or a positive integer\n");
            return EXIT_FAILURE;
        }
        timeout = (int)value;
    }
    path_length = strlen(argv[1]);
    if (path_length == 0 || path_length >= sizeof(address.sun_path)) {
        fprintf(stderr, "Socket path is empty or too long\n");
        return EXIT_FAILURE;
    }
    memset(clients, 0, sizeof(clients));
    for (i = 0; i < MAX_CLIENTS + 2; ++i) {
        descriptors[i].fd = -1;
        descriptors[i].events = POLLIN;
        descriptors[i].revents = 0;
    }
    if (pipe(wake_pipe) == -1 || nonblocking(wake_pipe[0]) == -1 ||
        nonblocking(wake_pipe[1]) == -1) {
        perror("signal pipe");
        goto cleanup;
    }
    memset(&action, 0, sizeof(action));
    sigemptyset(&action.sa_mask);
    action.sa_handler = handle_signal; /* Без SA_RESTART: poll может дать EINTR. */
    if (sigaction(SIGINT, &action, NULL) == -1 ||
        sigaction(SIGTERM, &action, NULL) == -1 ||
        sigaction(SIGUSR1, &action, NULL) == -1) {
        perror("sigaction");
        goto cleanup;
    }
    action.sa_handler = SIG_IGN;
    if (sigaction(SIGPIPE, &action, NULL) == -1) {
        perror("sigaction SIGPIPE");
        goto cleanup;
    }
    listener = socket(AF_UNIX, SOCK_STREAM, 0);
    if (listener == -1 || nonblocking(listener) == -1) {
        perror("socket/nonblocking");
        goto cleanup;
    }
    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    memcpy(address.sun_path, argv[1], path_length + 1);
    /* Не удаляем существующий сокет или файл перед bind. */
    if (bind(listener, (struct sockaddr *)&address,
             (socklen_t)(offsetof(struct sockaddr_un, sun_path) +
                         path_length + 1)) == -1) {
        perror("bind");
        goto cleanup;
    }
    if (lstat(argv[1], &socket_info) == -1) {
        perror("lstat socket");
        goto cleanup;
    }
    identity_known = 1;
    if (listen(listener, 16) == -1) {
        perror("listen");
        goto cleanup;
    }
    descriptors[0].fd = listener;
    descriptors[1].fd = wake_pipe[0];
    puts("TIME         |  ID | NAME             | FILE                 | EVENT       |   MSG |   BYTES | TEXT");
    row(NULL, "LISTEN", 0, argv[1]);
    result = EXIT_SUCCESS;

    while (!stopping) {
        int ready, poll_errno;
        user_signal_seen = 0;
        ready = poll(descriptors, MAX_CLIENTS + 2, timeout);
        poll_errno = errno;
        if (ready == -1) {
            if (poll_errno == EINTR) {
                puts("POLL ready=-1 errno=EINTR");
                row(NULL, "INTERRUPTED", 0, user_signal_seen ?
                    "SIGUSR1 interrupted poll; retrying" : "signal interrupted poll");
                continue;
            }
            printf("POLL ready=-1 errno=%d\n", poll_errno);
            row(NULL, "ERROR", 0, strerror(poll_errno));
            result = EXIT_FAILURE;
            break;
        }
        printf("POLL ready=%d\n", ready);
        if (ready == 0) {
            row(NULL, "TIMEOUT", 0, "no descriptor became ready before timeout");
            continue;
        }
        if (stopping) {
            row(NULL, "STOP", 0, "termination requested");
            break;
        }
        if (descriptors[0].revents != 0) {
            char flags[64], detail[160];
            flags_text(descriptors[0].revents, flags);
            snprintf(detail, sizeof(detail), "listener fd=%d revents=%s", listener, flags);
            row(NULL, "POLL", 0, detail);
        }
        if (descriptors[0].revents & (POLLERR | POLLHUP | POLLNVAL)) {
            row(NULL, "ERROR", 0, "listening socket failed");
            result = EXIT_FAILURE;
            break;
        }
        if (descriptors[0].revents & POLLIN) {
            int connection = accept(listener, NULL, NULL);
            if (connection == -1) {
                if (errno != EINTR && errno != EAGAIN && errno != EWOULDBLOCK) {
                    row(NULL, "ERROR", 0, strerror(errno));
                    result = EXIT_FAILURE;
                    break;
                }
            } else {
                int slot;
                for (slot = 2; slot < MAX_CLIENTS + 2; ++slot) {
                    if (descriptors[slot].fd == -1) break;
                }
                if (slot == MAX_CLIENTS + 2 || nonblocking(connection) == -1) {
                    row(NULL, "ERROR", 0, slot == MAX_CLIENTS + 2 ?
                        "client limit reached (128)" : "cannot make client nonblocking");
                    close(connection);
                } else {
                    char detail[80];
                    free(clients[slot].line);
                    memset(&clients[slot], 0, sizeof(clients[slot]));
                    clients[slot].id = next_id++;
                    descriptors[slot].fd = connection;
                    descriptors[slot].revents = 0;
                    snprintf(detail, sizeof(detail), "accepted fd=%d; waiting for name and filename", connection);
                    row(&clients[slot], "CONNECT", 0, detail);
                }
            }
        }
        /* Один read на готового клиента обеспечивает справедливость. При
           POLLHUP остаток дочитывается в следующих немедленных poll. */
        for (i = 2; i < MAX_CLIENTS + 2 && !stopping; ++i) {
            struct client *client = &clients[i];
            short events = descriptors[i].revents;
            char flags[64], detail[192];
            ssize_t count;
            int read_errno;
            if (descriptors[i].fd == -1 || events == 0) continue;
            flags_text(events, flags);
            if (events & POLLNVAL) {
                snprintf(detail, sizeof(detail), "fd=%d revents=%s; invalid descriptor", descriptors[i].fd, flags);
                row(client, "ERROR", 0, detail);
                close_client(&descriptors[i], client);
                continue;
            }
            count = read(descriptors[i].fd, buffer, sizeof(buffer));
            read_errno = errno;
            snprintf(detail, sizeof(detail), "fd=%d revents=%s read=%ld%s%s",
                     descriptors[i].fd, flags, (long)count,
                     count < 0 ? ": " : "", count < 0 ? strerror(read_errno) : "");
            row(client, "POLL", 0, detail);
            if ((events & POLLHUP) && !client->hup_reported) {
                row(client, "HUP", 0, "POLLHUP reported; reading remaining bytes before EOF");
                client->hup_reported = 1;
            }
            if (count > 0) {
                if (consume(client, buffer, (size_t)count) == -1) {
                    close_client(&descriptors[i], client);
                }
            } else if (count == 0) {
                if (client->header_part != 2) {
                    row(client, "MALFORMED", 0, "EOF before both metadata lines");
                } else if (client->line_length > 0) {
                    /* Последнее сообщение файла может быть без '\n'. */
                    message_row(client);
                }
                row(client, "EOF", client->received, "read=0; connection closed");
                close_client(&descriptors[i], client);
            } else if (read_errno != EINTR && read_errno != EAGAIN &&
                       read_errno != EWOULDBLOCK) {
                row(client, "ERROR", 0, strerror(read_errno));
                close_client(&descriptors[i], client);
            } else if ((events & POLLERR) && read_errno != EINTR) {
                row(client, "ERROR", 0, "POLLERR without readable data; closing connection");
                close_client(&descriptors[i], client);
            }
        }
    }

cleanup:
    memset(&action, 0, sizeof(action));
    sigemptyset(&action.sa_mask);
    action.sa_handler = SIG_IGN;
    (void)sigaction(SIGINT, &action, NULL);
    (void)sigaction(SIGTERM, &action, NULL);
    (void)sigaction(SIGUSR1, &action, NULL);
    for (i = 2; i < MAX_CLIENTS + 2; ++i) {
        close_client(&descriptors[i], &clients[i]);
    }
    if (listener != -1) close(listener);
    if (wake_pipe[0] != -1) close(wake_pipe[0]);
    if (wake_pipe[1] != -1) close(wake_pipe[1]);
    if (identity_known) {
        struct stat current;
        if (lstat(argv[1], &current) == -1) {
            if (errno != ENOENT) {
                perror("lstat socket during cleanup");
                result = EXIT_FAILURE;
            }
        } else if (current.st_dev != socket_info.st_dev ||
                   current.st_ino != socket_info.st_ino || !S_ISSOCK(current.st_mode)) {
            fprintf(stderr, "Socket path changed; leaving it untouched\n");
            result = EXIT_FAILURE;
        } else if (unlink(argv[1]) == -1) {
            perror("unlink socket");
            result = EXIT_FAILURE;
        }
    }
    return output_failed ? EXIT_FAILURE : result;
}
