/* server31.c — Unix domain socket, много клиентов в одном
 * процессе через poll(2). Без fork и без потоков.
 *
 * Сборка:  gcc -Wall -Wextra -std=gnu11 -o server31 server31.c
 * Запуск:  ./server31
 * Стоп:    Ctrl+C / kill -TERM <pid>  (печатается статистика) */

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <sys/socket.h>
#include <sys/un.h>

#define SOCK_PATH      "/tmp/upper31.sock"
#define MAX_CLIENTS    64
#define LINE_CAP       512
#define READ_BUF       8192
#define LISTEN_BACKLOG 64

static int  sfd = -1;

static struct pollfd pf[1 + MAX_CLIENTS];
static char   line_buf[MAX_CLIENTS][LINE_CAP];
static size_t line_len[MAX_CLIENTS];

static struct timespec t_start;   /* старт сервера (CLOCK_MONOTONIC) */
static struct timespec t_first;   /* время первого сообщения */
static struct timespec t_last;    /* время последнего сообщения */

static long n_conn;               /* сколько было accept() */
static long n_msg;                /* сколько строк выведено */
static long n_byte;               /* сколько байт прочитано */
static long n_wake;               /* сколько раз вернулся poll() */

static volatile sig_atomic_t stop;

/* ---------- сигналы ---------- */
static void on_end(int sig)
{
    (void)sig;
    stop = 1;
}

/* ---------- метка времени ---------- */
static void stamp(void)
{
    struct timespec now;
    long sec, nsec;

    clock_gettime(CLOCK_MONOTONIC, &now);
    sec  = now.tv_sec  - t_start.tv_sec;
    nsec = now.tv_nsec - t_start.tv_nsec;
    if (nsec < 0) { nsec += 1000000000L; sec--; }

    printf("t=%5ld.%03ld ", sec, nsec / 1000000L);
}

/* ---------- вывод готовой строки ---------- */
static void emit(int slot, int fd, const char *s, size_t n)
{
    size_t i;

    (void)slot;
    clock_gettime(CLOCK_MONOTONIC, &t_last);
    if (n_msg == 0) t_first = t_last;

    stamp();
    printf("fd=%-3d | ", fd);
    for (i = 0; i < n; i++)
        putchar(toupper((unsigned char)s[i]));
    putchar('\n');
    fflush(stdout);

    n_msg++;
}

/* ---------- накопление строк из потока ---------- */
static void feed(int slot, int fd, const char *b, ssize_t n)
{
    ssize_t i;

    for (i = 0; i < n; i++) {
        if (b[i] == '\n') {
            if (line_len[slot])
                emit(slot, fd, line_buf[slot], line_len[slot]);
            line_len[slot] = 0;
        } else if (line_len[slot] + 1 < LINE_CAP) {
            line_buf[slot][line_len[slot]++] = b[i];
        } else {
            line_len[slot] = 0;
        }
    }
}

/* ---------- приём соединений ---------- */
static void accept_clients(void)
{
    int c;

    while ((c = accept(sfd, NULL, NULL)) >= 0) {
        int slot = -1;
        int i;
        int fl;

        for (i = 1; i < 1 + MAX_CLIENTS; i++)
            if (pf[i].fd == -1) { slot = i; break; }

        if (slot < 0) { close(c); continue; }

        fl = fcntl(c, F_GETFL, 0);
        fcntl(c, F_SETFL, fl | O_NONBLOCK);

        pf[slot].fd     = c;
        pf[slot].events = POLLIN;
        n_conn++;
    }
}

/* ---------- чтение от клиентов и обработка событий ---------- */
static void handle_clients(char *buf, size_t bufsz)
{
    int i;

    for (i = 1; i < 1 + MAX_CLIENTS; i++) {
        ssize_t n;

        if (pf[i].fd < 0)
            continue;
        if (!(pf[i].revents & (POLLIN | POLLHUP | POLLERR)))
            continue;

        n = read(pf[i].fd, buf, bufsz);
        if (n > 0) {
            n_byte += n;
            feed(i - 1, pf[i].fd, buf, n);
        } else if (n == 0) {
            int left = 0;
            int j;

            close(pf[i].fd);
            pf[i].fd     = -1;
            pf[i].events = 0;
            line_len[i - 1] = 0;

            for (j = 1; j < 1 + MAX_CLIENTS; j++)
                if (pf[j].fd > 0) left++;

            stamp();
            printf("fd closed, осталось %d\n", left);
        } else if (errno != EAGAIN && errno != EWOULDBLOCK && errno != EINTR) {
            close(pf[i].fd);
            pf[i].fd     = -1;
            pf[i].events = 0;
        }
    }
}

int main(void)
{
    struct sockaddr_un addr;
    struct sigaction sa;
    char buf[READ_BUF];
    int i;

    /* --- сигналы --- */
    memset(&sa, 0, sizeof sa);
    sa.sa_handler = on_end;   /* без SA_RESTART: poll() вернёт EINTR */
    sigaction(SIGINT,  &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    signal(SIGPIPE, SIG_IGN);

    /* --- слушающий сокет --- */
    unlink(SOCK_PATH);
    sfd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (sfd < 0) { perror("socket"); return 1; }

    memset(&addr, 0, sizeof addr);
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCK_PATH, sizeof addr.sun_path - 1);

    if (bind(sfd, (void *)&addr, sizeof addr) < 0 ||
        listen(sfd, LISTEN_BACKLOG) < 0) {
        perror("bind/listen");
        return 1;
    }

    {
        int fl = fcntl(sfd, F_GETFL, 0);
        fcntl(sfd, F_SETFL, fl | O_NONBLOCK);
    }

    /* --- начальное состояние poll-массива --- */
    for (i = 0; i < 1 + MAX_CLIENTS; i++) {
        pf[i].fd     = -1;
        pf[i].events = 0;
    }
    pf[0].fd     = sfd;
    pf[0].events = POLLIN;

    clock_gettime(CLOCK_MONOTONIC, &t_start);

    printf("Server 31 (poll(2), один процесс) %s pid=%d\n",
           SOCK_PATH, (int)getpid());
    fflush(stdout);

    /* --- главный цикл событий --- */
    while (!stop) {
        int r = poll(pf, 1 + MAX_CLIENTS, -1);

        if (r < 0) {
            if (errno == EINTR) continue;   /* сигнал — проверим stop */
            perror("poll");
            break;
        }
        n_wake++;

        if (pf[0].revents & POLLIN)
            accept_clients();

        handle_clients(buf, sizeof buf);
    }

    /* --- итоговая статистика --- */
    printf("\n===== ИТОГ (server31, poll(2)) =====\n");
    printf("клиентов=%ld  сообщений=%ld  байт=%ld  пробуждений poll=%ld\n",
           n_conn, n_msg, n_byte, n_wake);

    if (n_msg > 0) {
        double el = (t_last.tv_sec  - t_first.tv_sec)
                  + (t_last.tv_nsec - t_first.tv_nsec) / 1e9;
        printf("время %0.3f с", el);
        if (el > 0)
            printf(" -> %0.0f сообщ/с, %0.0f КБ/с",
                   n_msg / el, n_byte / el / 1024.0);
        printf("\n");
    }

    for (i = 1; i < 1 + MAX_CLIENTS; i++)
        if (pf[i].fd > 0) close(pf[i].fd);

    close(sfd);
    unlink(SOCK_PATH);
    return 0;
}