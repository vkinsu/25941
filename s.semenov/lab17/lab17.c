#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <termios.h>
#include <ctype.h>
#include <signal.h>

#define MAXCOL 40
#define MAXBUF 4096

static struct termios orig_termios; 
static int use_termios = 0;

void signal_handler(int sig) {
    if (use_termios) {
        tcsetattr(STDIN_FILENO, TCSANOW, &orig_termios);
    }
    write(STDOUT_FILENO, "\n", 1); // Перенос строки для красоты
    _exit(0); // Мгновенный выход
}

// Функция для отслеживания начала слова
static void recompute_word(const char *buf, int len, int col,
                           int *word_start, int *word_start_col) {
    int i = len;
    while (i > 0 && buf[i-1] != ' ') i--;
    if (i == len) { *word_start = -1; *word_start_col = -1; return; }
    *word_start = i;
    int c = col - (len - i);
    *word_start_col = c < 0 ? 0 : c;
}

int main(void) {
    struct termios orig, raw;
    int use_termios = (tcgetattr(STDIN_FILENO, &orig) == 0);
    if (use_termios) {
        raw = orig;
        raw.c_lflag &= ~(ECHO | ICANON | ISIG);
        raw.c_cc[VMIN] = 1;
        raw.c_cc[VTIME] = 0;
        tcsetattr(STDIN_FILENO, TCSANOW, &raw);
    }

    signal(SIGINT, signal_handler);
    signal(SIGQUIT, signal_handler);

    int erase = use_termios ? orig.c_cc[VERASE] : 0x7f;
    int kill  = use_termios ? orig.c_cc[VKILL]  : 0x15;
    unsigned char ctrl_w = 0x17, ctrl_d = 0x04, ctrl_g = 0x07;

    char buf[MAXBUF];
    int len = 0, col = 0;
    int word_start = -1, word_start_col = -1;

    while (1) {
        unsigned char c;
        if (read(STDIN_FILENO, &c, 1) != 1) break;

        if (c == 0x1B) { // Если нажали Esc
            unsigned char seq[2];
            if (read(STDIN_FILENO, &seq[0], 1) == 1) {
                if (seq[0] == '[') { // Это CSI последовательность (стрелки)
                    if (read(STDIN_FILENO, &seq[1], 1) == 1) {
                        switch(seq[1]) {
                            case 'A':
                                write(STDOUT_FILENO, &ctrl_g, 1);
                                break;
                            case 'B':
                                write(STDOUT_FILENO, &ctrl_g, 1);
                                break;
                            case 'C':
                                write(STDOUT_FILENO, &ctrl_g, 1);
                                break;
                            case 'D':
                                write(STDOUT_FILENO, &ctrl_g, 1);
                                break;
                        }
                    }
                }
            }
            continue;
        }

        if (c == ctrl_d) {
            if (len == 0) break;
            write(STDOUT_FILENO, &ctrl_g, 1);
            continue;
        }
        if (c == erase) {
            if (col == 0) { write(STDOUT_FILENO, &ctrl_g, 1); continue; }
            len--; col--;
            write(STDOUT_FILENO, "\b \b", 3);
            recompute_word(buf, len, col, &word_start, &word_start_col);
            continue;
        }
        if (c == kill) {
            for (int i = 0; i < col; i++) write(STDOUT_FILENO, "\b \b", 3);
            len = 0; col = 0;
            word_start = word_start_col = -1;
            continue;
        }
        if (c == ctrl_w) {
            while (len > 0 && buf[len-1] == ' ') {
                len--; col--;
                write(STDOUT_FILENO, "\b \b", 3);
            }
            while (len > 0 && buf[len-1] != ' ') {
                len--; col--;
                write(STDOUT_FILENO, "\b \b", 3);
            }
            recompute_word(buf, len, col, &word_start, &word_start_col);
            continue;
        }
        if (c == '\n' || c == '\r') {
            write(STDOUT_FILENO, "\n", 1);
            len = 0; col = 0;
            word_start = word_start_col = -1;
            continue;
        }
        if (!isprint(c)) {
            write(STDOUT_FILENO, &ctrl_g, 1);
            continue;
        }
        if (c == ' ') {
            if (col >= MAXCOL) { write(STDOUT_FILENO, &ctrl_g, 1); continue; }
            buf[len++] = ' ';
            write(STDOUT_FILENO, &c, 1);
            col++;
            word_start = word_start_col = -1;
            continue;
        }

        int at_word_start = (len == 0 || buf[len-1] == ' ');

        // Перенос слов
        if (col + 1 > MAXCOL) {
            // Если начало - перенос
            if (at_word_start) {
                write(STDOUT_FILENO, "\n", 1);
                col = 0;
                buf[len++] = c;
                write(STDOUT_FILENO, &c, 1);
                col++;
                word_start = len - 1;
                word_start_col = 0;
            // Если слово отделено и в конце - удалениеб копирование на следующую строку
            } else if (word_start_col > 0) {
                int wlen = col - word_start_col;
                for (int i = 0; i < wlen; i++) write(STDOUT_FILENO, "\b \b", 3);
                write(STDOUT_FILENO, "\n", 1);
                for (int i = word_start; i < len; i++)
                    write(STDOUT_FILENO, &buf[i], 1);
                write(STDOUT_FILENO, &c, 1);
                buf[len++] = c;
                col = wlen + 1;
                word_start_col = 0;
            // Если слово первое и слишком длинное
            } else {
                write(STDOUT_FILENO, "\n", 1);
                col = 0;
                write(STDOUT_FILENO, &c, 1);
                buf[len++] = c;
                col++;
            }
        } else {
            buf[len++] = c;
            write(STDOUT_FILENO, &c, 1);
            col++;
            if (at_word_start) {
                word_start = len - 1;
                word_start_col = col - 1;
            }
        }
    }
    if (use_termios) tcsetattr(STDIN_FILENO, TCSANOW, &orig);
    return 0;
}