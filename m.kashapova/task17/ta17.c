#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <termios.h>
#include <ctype.h>

#define MAX 4096
#define WIDTH 40

struct termios old;
char line[MAX];
int len = 0;
int rows = 0;

void restore() {
    tcsetattr(STDIN_FILENO, TCSANOW, &old);
}

void beep() {
    putchar('\a');
    fflush(stdout);
}

void redraw() {
    printf("\r");

    if (rows > 0)
        printf("\033[%dA", rows);

    printf("\033[J");

    int col = 0;
    rows = 0;

    for (int i = 0; i < len;) {
        if (line[i] == ' ') {
            if (col == WIDTH) {
                putchar('\n');
                rows++;
                col = 0;
            }

            putchar(' ');
            col++;
            i++;
        } else {
            int j = i;

            while (j < len && line[j] != ' ')
                j++;

            int word = j - i;

            if (col > 0 && col + word > WIDTH) {
                putchar('\n');
                rows++;
                col = 0;
            }

            while (i < j) {
                if (col == WIDTH) {
                    putchar('\n');
                    rows++;
                    col = 0;
                }

                putchar(line[i++]);
                col++;
            }
        }
    }

    fflush(stdout);
}

int main() {
    struct termios term;

    if (tcgetattr(STDIN_FILENO, &old) == -1) {
        perror("ошибка tcgetattr");
        return 1;
    }

    term = old;

    term.c_lflag &= ~(ICANON | ECHO | ISIG | IEXTEN);
    term.c_iflag &= ~IXON;
    term.c_cc[VMIN] = 1;
    term.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSANOW, &term) == -1) {
        perror("ошибка tcsetattr");
        return 1;
    }

    atexit(restore);

    unsigned char erase = old.c_cc[VERASE];
    unsigned char kill = old.c_cc[VKILL];
    unsigned char c;

    while (read(STDIN_FILENO, &c, 1) == 1) {

        if (c == 4 && len == 0)
            break;

        // Обработка стрелок клавиатуры
        if (c == 27) {
            unsigned char c1, c2;

            if (read(STDIN_FILENO, &c1, 1) == 1 &&
                read(STDIN_FILENO, &c2, 1) == 1) {

                if (c1 == '[' && (c2 == 'A' || c2 == 'B' ||
                                  c2 == 'C' || c2 == 'D')) {
                    beep();
                }
            }

            continue;
        }

        // Backspace
        if (c == erase || c == 127 || c == 8) {
            if (len > 0) {
                len--;
                redraw();
            } else {
                beep();
            }
        }

        // Ctrl + U
        else if (c == kill) {
            len = 0;
            redraw();
        }

        // Ctrl + W
        else if (c == 23) {
            while (len > 0 && line[len - 1] == ' ')
                len--;

            while (len > 0 && line[len - 1] != ' ')
                len--;

            redraw();
        }

        // Enter
        else if (c == '\n' || c == '\r') {
            putchar('\n');
            fflush(stdout);
            len = 0;
            rows = 0;
        }

        // Ctrl + C
        else if (c == 3) {
            beep();
        }

        // Ввод печатаемых символов
        else if (isprint(c)) {
            if (len < MAX - 1) {
                line[len++] = c;
                redraw();
            } else {
                beep();
            }
        }

        // Остальные непечатаемые символы
        else {
            beep();
        }
    }

    printf("\nПрограмма завершена\n");
    return 0;
}
