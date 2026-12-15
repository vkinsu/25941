#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <unistd.h>
#include <termios.h>
#include <ctype.h>
#include <string.h>
#include <signal.h>
#include <errno.h>

#define WIDTH 40

static struct termios old;

void erase(int n)
{
    while (n-- > 0)
        write(1, "\b \b", 3);
}

void stop(int sig)
{
    tcsetattr(0, TCSANOW, &old);
    _exit(128 + sig);
}

int main(void)
{
    struct termios t;
    unsigned char c;
    char line[WIDTH];
    int len = 0, start, esc = 0;
    ssize_t n;

    if (tcgetattr(0, &old) == -1) {
        perror("tcgetattr");
        return 1;
    }

    t = old;
    t.c_lflag &= ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
    t.c_iflag &= ~(IXON | IXOFF | ISTRIP | IGNCR | INLCR);
    t.c_iflag |= ICRNL;
    t.c_oflag &= ~OPOST;
    t.c_cc[VMIN] = 1;
    t.c_cc[VTIME] = 0;

    signal(SIGTERM, stop);
    signal(SIGHUP, stop);
    signal(SIGINT, stop);
    signal(SIGQUIT, stop);

    if (tcsetattr(0, TCSANOW, &t) == -1) {
        perror("tcsetattr");
        return 1;
    }

    while ((n = read(0, &c, 1)) == 1) {
        /* Ignore arrow/function-key escape sequences. */
        if (c == 27) {
            write(1, "\a", 1);
            esc = 1;
            continue;
        }
        if (esc == 1) {
            esc = 0;
            if (c == '[' || c == 'O') {
                esc = 2;
                continue;
            }
        }
        else if (esc == 2) {
            if (c >= 0x20 && c <= 0x3f)
                continue;
            esc = 0;
            if (c >= 0x40 && c <= 0x7e)
                continue;
        }

        if (old.c_cc[VERASE] != _POSIX_VDISABLE &&
            c == old.c_cc[VERASE]) {
            if (len > 0) {
                erase(1);
                len--;
            }
        }
        else if (old.c_cc[VKILL] != _POSIX_VDISABLE &&
                 c == old.c_cc[VKILL]) {
            erase(len);
            len = 0;
        }
        else if (c == 23) {  /* Ctrl-W */
            start = len;
            while (len > 0 && line[len - 1] == ' ')
                len--;
            while (len > 0 && line[len - 1] != ' ')
                len--;
            erase(start - len);
        }
        else if (c == 4 && len == 0) {  /* Ctrl-D */
            break;
        }
        else if (!isprint(c)) {
            write(1, "\a", 1);
        }
        else {
            if (len == WIDTH) {
                start = len;
                if (c != ' ') {
                    while (start > 0 && line[start - 1] != ' ')
                        start--;
                    if (start == 0)
                        start = len; /* A single word longer than 40. */
                }

                erase(len - start);
                write(1, "\r\n", 2);
                memmove(line, line + start, len - start);
                len -= start;
                write(1, line, len);
            }

            line[len++] = c;
            write(1, &c, 1);
        }
    }

    write(1, "\r\n", 2);
    if (tcsetattr(0, TCSAFLUSH, &old) == -1) {
        perror("tcsetattr");
        return 1;
    }
    if (n == -1) {
        perror("read");
        return 1;
    }
    return 0;
}
