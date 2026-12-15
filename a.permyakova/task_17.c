#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <unistd.h>
#include <signal.h>
#include <sys/types.h>
#include <termios.h>

#define MAXCOL 40
#define CTRL_W 0x17

#ifndef _POSIX_VDISABLE
#define _POSIX_VDISABLE 0
#endif

static struct termios saved;
static struct termios rawmode;
static volatile sig_atomic_t saved_ok = 0;

static void restore(void)
{
    if (saved_ok)
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &saved);
}

static void set_handler(int sig, void (*fn)(int))
{
    struct sigaction sa;
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = fn;
    sigemptyset(&sa.sa_mask);
    sigaction(sig, &sa, NULL);
}

static void on_term(int sig)
{
    restore();
    (void)write(STDOUT_FILENO, "\r\n", 2);
    _exit(128 + sig);
}

static void on_tstp(int sig);

static void on_cont(int sig)
{
    (void)sig;
    if (saved_ok) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &rawmode);
        set_handler(SIGTSTP, on_tstp);
    }
}

static void on_tstp(int sig)
{
    sigset_t s;
    (void)sig;
    restore();
    set_handler(SIGTSTP, SIG_DFL);
    sigemptyset(&s);
    sigaddset(&s, SIGTSTP);
    sigprocmask(SIG_UNBLOCK, &s, NULL);
    raise(SIGTSTP);
    if (saved_ok) {
        tcsetattr(STDIN_FILENO, TCSAFLUSH, &rawmode);
        set_handler(SIGTSTP, on_tstp);
    }
}

static void out(const char *s, size_t n)
{
    while (n > 0) {
        ssize_t r = write(STDOUT_FILENO, s, n);
        if (r < 0) {
            if (errno == EINTR)
                continue;
            return;
        }
        s += r;
        n -= (size_t)r;
    }
}

static void bell(void)      { out("\a", 1); }
static void newline(void)   { out("\r\n", 2); }
static void erase_one(void) { out("\b \b", 3); }

static void put_char(char *buf, size_t *len, char c)
{
    if (*len == MAXCOL) {
        if (c == ' ' || buf[MAXCOL - 1] == ' ') {
            newline();
            *len = 0;
            if (c == ' ')
                return;
        } else {
            size_t i = MAXCOL;
            while (i > 0 && buf[i - 1] != ' ')
                i--;
            if (i == 0) {
                newline();
                *len = 0;
            } else {
                size_t wl = MAXCOL - i, k;
                for (k = 0; k < wl; k++)
                    erase_one();
                newline();
                memmove(buf, buf + i, wl);
                out(buf, wl);
                *len = wl;
            }
        }
    }
    buf[(*len)++] = c;
    out(&c, 1);
}

int main(void)
{
    char buf[MAXCOL + 1];
    size_t len = 0;
    unsigned char c;
    ssize_t r;
    cc_t c_erase, c_kill, c_eof;

    if (!isatty(STDIN_FILENO)) {
        fprintf(stderr, "stdin is not a terminal\n");
        return 1;
    }
    if (tcgetattr(STDIN_FILENO, &saved) == -1) {
        perror("tcgetattr");
        return 1;
    }

    c_erase = saved.c_cc[VERASE];
    c_kill  = saved.c_cc[VKILL];
    c_eof   = saved.c_cc[VEOF];

    rawmode = saved;
    rawmode.c_lflag &= ~(ICANON | ECHO | IEXTEN);
    rawmode.c_iflag &= ~(IXON | ICRNL | INLCR | IGNCR);
    rawmode.c_cc[VMIN] = 1;
    rawmode.c_cc[VTIME] = 0;

    saved_ok = 1;
    atexit(restore);

    set_handler(SIGINT,  on_term);
    set_handler(SIGTERM, on_term);
    set_handler(SIGHUP,  on_term);
    set_handler(SIGQUIT, on_term);
    set_handler(SIGTSTP, on_tstp);
    set_handler(SIGCONT, on_cont);

    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &rawmode) == -1) {
        perror("tcsetattr");
        saved_ok = 0;
        return 1;
    }

    for (;;) {
        r = read(STDIN_FILENO, &c, 1);
        if (r < 0) {
            if (errno == EINTR)
                continue;
            perror("read");
            break;
        }
        if (r == 0)
            break;

        if (c_eof != _POSIX_VDISABLE && c == c_eof) {
            if (len == 0)
                break;
            bell();
        } else if (c_erase != _POSIX_VDISABLE && c == c_erase) {
            if (len > 0) {
                len--;
                erase_one();
            }
        } else if (c_kill != _POSIX_VDISABLE && c == c_kill) {
            while (len > 0) {
                len--;
                erase_one();
            }
        } else if (c == CTRL_W) {
            while (len > 0 && buf[len - 1] == ' ') {
                len--;
                erase_one();
            }
            while (len > 0 && buf[len - 1] != ' ') {
                len--;
                erase_one();
            }
        } else if (c == '\n' || c == '\r') {
            newline();
            len = 0;
        } else if (isprint(c)) {
            put_char(buf, &len, (char)c);
        } else {
            bell();
        }
    }

    newline();
    return 0;
}
