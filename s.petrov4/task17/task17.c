#define _POSIX_C_SOURCE 200809L

#include <ctype.h>
#include <errno.h>
#include <poll.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

enum { COLUMNS = 40, CTRL_D = 4, CTRL_G = 7, CTRL_W = 23, ESC = 27 };
enum { ESC_TIMEOUT_MS = 100 };
enum EscapeState { ESC_NONE, ESC_PREFIX, ESC_SEQUENCE };

static struct termios original;

static void restore_and_exit(int signo)
{
    tcsetattr(STDIN_FILENO, TCSANOW, &original);
    _exit(128 + signo);
}

static size_t word_start(const char line[], size_t end)
{
    while (end > 0 && line[end - 1] != ' ') {
        --end;
    }
    return end;
}

static void erase_suffix(const char line[], size_t length, size_t keep)
{
    if (keep == length) {
        return;
    }

    /* Затираем хвост пробелами и ставим курсор после оставшегося текста. */
    putchar('\r');
    fwrite(line, 1, keep, stdout);
    for (size_t i = keep; i < length; ++i) {
        putchar(' ');
    }
    putchar('\r');
    fwrite(line, 1, keep, stdout);
}

static size_t wrap_line(char line[], size_t length, unsigned char next)
{
    size_t keep = next == ' ' ? length : word_start(line, length);

    if (keep == 0) {
        /* Слово длиннее строки приходится разорвать. */
        keep = length;
    }

    erase_suffix(line, length, keep);
    fputs("\r\n", stdout);

    size_t moved = length - keep;
    memmove(line, line + keep, moved);
    fwrite(line, 1, moved, stdout);
    return moved;
}

int main(void)
{
    if (tcgetattr(STDIN_FILENO, &original) == -1) {
        perror("tcgetattr");
        return 1;
    }
    if (!isatty(STDOUT_FILENO)) {
        fputs("Output must be a terminal.\n", stderr);
        return 1;
    }

    if (fputs(
            "Line editor - ASCII input, 40 columns\n"
            "ERASE (usually Backspace) - delete last character\n"
            "KILL (usually Ctrl+U) - clear current line\n"
            "Ctrl+W - delete last word and trailing spaces\n"
            "Ctrl+D on an empty line - exit\n"
            "Enter, arrows and other control keys - bell\n\n",
            stdout) == EOF || fflush(stdout) == EOF) {
        perror("stdout");
        return 1;
    }

    struct sigaction action = {0};
    action.sa_handler = restore_and_exit;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGHUP, &action, NULL) == -1 ||
        sigaction(SIGINT, &action, NULL) == -1 ||
        sigaction(SIGQUIT, &action, NULL) == -1 ||
        sigaction(SIGTERM, &action, NULL) == -1) {
        perror("sigaction");
        return 1;
    }

    cc_t erase = original.c_cc[VERASE];
    cc_t kill = original.c_cc[VKILL];
    struct termios editor = original;

    /* Управляющие символы обрабатывает редактор, а не драйвер терминала. */
    editor.c_lflag &= ~(ECHO | ECHONL | ICANON | ISIG | IEXTEN);
    editor.c_iflag &= ~(BRKINT | ICRNL | IGNCR | INLCR | ISTRIP | IXON | IXOFF | PARMRK);
    editor.c_oflag &= ~OPOST;
    editor.c_cc[VMIN] = 1;
    editor.c_cc[VTIME] = 0;
    if (tcsetattr(STDIN_FILENO, TCSANOW, &editor) == -1) {
        perror("tcsetattr");
        return 1;
    }

    char line[COLUMNS];
    size_t length = 0;
    const char *failed_operation = NULL;
    enum EscapeState escape = ESC_NONE;

    for (;;) {
        if (escape != ESC_NONE) {
            struct pollfd input = { .fd = STDIN_FILENO, .events = POLLIN };
            int ready = poll(&input, 1, ESC_TIMEOUT_MS);
            if (ready == 0) {
                escape = ESC_NONE;
                continue;
            }
            if (ready == -1) {
                if (errno == EINTR) {
                    continue;
                }
                failed_operation = "poll";
                break;
            }
        }

        unsigned char ch;
        ssize_t count = read(STDIN_FILENO, &ch, 1);

        if (count == 0) {
            break;
        }
        if (count == -1) {
            if (errno == EINTR) {
                continue;
            }
            failed_operation = "read";
            break;
        }

        /* Стрелки приходят последовательностями ESC [ или ESC O. */
        if (escape == ESC_PREFIX) {
            escape = ESC_NONE;
            if (ch == '[' || ch == 'O') {
                escape = ESC_SEQUENCE;
                continue;
            }
        } else if (escape == ESC_SEQUENCE) {
            if (ch >= 0x20 && ch <= 0x3f) {
                continue;
            }
            escape = ESC_NONE;
            if (ch >= 0x40 && ch <= 0x7e) {
                continue;
            }
        }

        size_t keep = length;
        if (erase != _POSIX_VDISABLE && ch == erase) {
            if (length > 0) {
                --keep;
            }
        } else if (kill != _POSIX_VDISABLE && ch == kill) {
            keep = 0;
        } else if (ch == CTRL_W) {
            while (keep > 0 && line[keep - 1] == ' ') {
                --keep;
            }
            keep = word_start(line, keep);
        } else if (ch == CTRL_D) {
            if (length == 0) {
                break;
            }
        } else if (isprint(ch)) {
            if (length == COLUMNS) {
                length = wrap_line(line, length, ch);
            }
            line[length++] = (char)ch;
            keep = length;
            putchar(ch);
        } else {
            putchar(CTRL_G);
            if (ch == ESC) {
                escape = ESC_PREFIX;
            }
        }

        erase_suffix(line, length, keep);
        length = keep;
        if (fflush(stdout) == EOF || ferror(stdout)) {
            failed_operation = "terminal output";
            break;
        }
    }

    int saved_errno = errno;
    int restore_result = tcsetattr(STDIN_FILENO, TCSANOW, &original);
    if (restore_result == -1) {
        perror("tcsetattr restore");
    }
    if (failed_operation != NULL) {
        errno = saved_errno;
        perror(failed_operation);
    }

    return failed_operation != NULL || restore_result == -1;
}
