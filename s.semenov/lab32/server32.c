/* server32.c — Unix domain socket, много клиентов в одном процессе
 * через SIGPOLL (асинхронный I/O). Без poll/select, без fork, без потоков.
 *
 * Сборка (Solaris):  gcc -Wall -Wextra -std=gnu11 -D__EXTENSIONS__ \
 *                        -o server32 server32.c -lsocket -lnsl
 * Запуск:  ./server32
 * Стоп:    Ctrl+C / kill -TERM <pid>  (печатается статистика) */

#include <ctype.h>
#include <errno.h>
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include <unistd.h>

#include <sys/socket.h>
#include <sys/un.h>
#include <sys/ioctl.h>
#include <sys/stream.h>
#include <sys/stropts.h>
#include <sys/filio.h>

#ifndef SIGIO
#define SIGIO SIGPOLL       /* в Solaris это один и тот же сигнал (22) */
#endif

#define SOCK_PATH      "/tmp/upper32_a.sock"
#define MAX_CLIENTS    64
#define LINE_CAP       512
#define READ_BUF       8192
#define LISTEN_BACKLOG 64
#define MAXRD          32   /* максимум read() с одного fd за проход */

static int  sfd = -1;

static int    fd[MAX_CLIENTS];
static char   line_buf[MAX_CLIENTS][LINE_CAP];
static size_t line_len[MAX_CLIENTS];

static struct timespec t_start;   /* старт сервера (CLOCK_MONOTONIC) */
static struct timespec t_first;   /* время первого сообщения */
static struct timespec t_last;    /* время последнего сообщения */

static long n_conn;               /* сколько было accept() */
static long n_msg;                /* сколько строк выведено */
static long n_byte;               /* сколько байт прочитано */
static long n_wake;               /* сколько раз вернулся sigsuspend() */

static volatile sig_atomic_t stop;
static volatile sig_atomic_t pend;
static sigset_t sleep_mask;

/* ---------- сигналы ---------- */
static void on_end(int sig) { (void)sig; stop = 1; }
static void on_io(int sig)  { (void)sig; pend = 1; }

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
static void emit(int slot, int f, const char *s, size_t n)
{
    size_t i;

    (void)slot;
    clock_gettime(CLOCK_MONOTONIC, &t_last);
    if (n_msg == 0) t_first = t_last;

    stamp();
    printf("fd=%-3d | ", f);
    for (i = 0; i < n; i++)
        putchar(toupper((unsigned char)s[i]));
    putchar('\n');
    fflush(stdout);

    n_msg++;
}

/* ---------- накопление строк из потока ---------- */
static void feed(int slot, int f, const char *b, ssize_t n)
{
    ssize_t i;

    for (i = 0; i < n; i++) {
        if (b[i] == '\n') {
            if (line_len[slot])
                emit(slot, f, line_buf[slot], line_len[slot]);
            line_len[slot] = 0;
        } else if (line_len[slot] + 1 < LINE_CAP) {
            line_buf[slot][line_len[slot]++] = b[i];
        } else {
            line_len[slot] = 0;
        }
    }
}

/* ---------- поставить сокет на SIGPOLL и в неблокирующий режим ---------- */
static void arm_sig(int f)
{
    int on = 1;
    int fl = fcntl(f, F_GETFL, 0);

    fcntl(f, F_SETOWN, getpid());
    fcntl(f, F_SETFL, (fl < 0 ? 0 : fl) | O_NONBLOCK);
    (void) ioctl(f, FIOASYNC, &on);
    if (ioctl(f, I_SETSIG, S_INPUT | S_MSG | S_HANGUP | S_ERROR) < 0)
        perror("I_SETSIG");
}

/* ---------- приём соединений (до EAGAIN) ---------- */
static void accept_clients(void)
{
    int c;

    while ((c = accept(sfd, NULL, NULL)) >= 0) {
        int slot = -1;
        int i;

        for (i = 0; i < MAX_CLIENTS; i++)
            if (fd[i] == 0) { slot = i; break; }

        if (slot < 0) { close(c); continue; }

        fd[slot] = c;
        line_len[slot] = 0;
        arm_sig(c);
        n_conn++;
    }
}

/* ---------- чтение от клиентов (до EAGAIN), не блокируясь ---------- */
static void handle_clients(char *buf, size_t bufsz, int *busy)
{
    int i;

    for (i = 0; i < MAX_CLIENTS; i++) {
        int reps = 0;
        ssize_t n;

        if (fd[i] <= 0)
            continue;

        for (;;) {
            n = read(fd[i], buf, bufsz);
            if (n > 0) {
                n_byte += n;
                feed(i, fd[i], buf, n);
                if (++reps >= MAXRD) { *busy = 1; break; }
                continue;
            }
            if (n < 0 && errno == EINTR) continue;
            if (n < 0 && (errno == EAGAIN || errno == EWOULDBLOCK)) break;
            if (n == 0) {
                int left = 0, j;
                close(fd[i]);
                fd[i] = 0;
                line_len[i] = 0;
                for (j = 0; j < MAX_CLIENTS; j++) if (fd[j] > 0) left++;
                stamp();
                printf("fd closed, осталось %d\n", left);
            } else {
                close(fd[i]);
                fd[i] = 0;
                line_len[i] = 0;
            }
            break;
        }
    }
}

int main(void)
{
    struct sockaddr_un addr;
    struct sigaction sa;
    sigset_t blk;
    char buf[READ_BUF];
    int i;

    /* --- сигналы --- */
    memset(&sa, 0, sizeof sa);
    sa.sa_flags = 0;                      /* без SA_RESTART — sigsuspend прервётся */
    sa.sa_handler = on_end;
    sigaction(SIGINT,  &sa, NULL);
    sigaction(SIGTERM, &sa, NULL);
    sa.sa_handler = on_io;
    sigaction(SIGIO, &sa, NULL);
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

    arm_sig(sfd);

    /* --- SIGIO заблокирован; sigsuspend() атомарно снимет маску и уснёт.
     *     Гонки «проверил pend — собрался спать — сигнал пришёл» нет. --- */
    sigemptyset(&blk); sigaddset(&blk, SIGIO);
    sigemptyset(&sleep_mask);
    sigprocmask(SIG_BLOCK, &blk, &sleep_mask);

    for (i = 0; i < MAX_CLIENTS; i++) { fd[i] = 0; line_len[i] = 0; }

    clock_gettime(CLOCK_MONOTONIC, &t_start);

    printf("Server 32 (SIGPOLL + sigsuspend, один процесс) %s pid=%d\n",
           SOCK_PATH, (int)getpid());
    fflush(stdout);

    /* --- главный цикл событий --- */
    while (!stop) {
        int busy = 0;

        while (!pend && !stop)
            sigsuspend(&sleep_mask);      /* сон в ядре; будит SIGPOLL */

        if (stop) break;
        pend = 0;
        n_wake++;

        accept_clients();
        handle_clients(buf, sizeof buf, &busy);

        if (busy) pend = 1;               /* очередь не пуста — не спать */
    }

    /* --- итоговая статистика --- */
    printf("\n===== ИТОГ (server32, SIGPOLL) =====\n");
    printf("клиентов=%ld  сообщений=%ld  байт=%ld  пробуждений=%ld\n",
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

    for (i = 0; i < MAX_CLIENTS; i++)
        if (fd[i] > 0) close(fd[i]);

    close(sfd);
    unlink(SOCK_PATH);
    return 0;
}