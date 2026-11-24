#include <ctype.h>
#include <stdio.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#define WIDTH 40

void erase_char(int *length) {
    if (*length > 0) {
        (*length)--;
        printf("\b \b");
    }
}

int main(void) {
    struct termios old, mode;

    if (tcgetattr(STDIN_FILENO, &old) == -1) {
        perror("tcgetattr");
        return 1;
    }

    mode = old;
    mode.c_lflag &= ~(ICANON | ECHO | ISIG | IEXTEN);
    mode.c_iflag &= ~IXON;
    mode.c_cc[VMIN] = 1;
    mode.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSANOW, &mode) == -1) {
        perror("tcsetattr");
        return 1;
    }

    char line[WIDTH];
    int length = 0;
    unsigned char c;
    ssize_t n;

    while ((n = read(STDIN_FILENO, &c, 1)) > 0) {
        if (c == old.c_cc[VERASE]) {
            erase_char(&length);
        } else if (c == old.c_cc[VKILL]) {
            while (length > 0) {
                erase_char(&length);
            }
        } else if (c == 23) {
            while (length > 0 && line[length - 1] == ' ') {
                erase_char(&length);
            }

            while (length > 0 && line[length - 1] != ' ') {
                erase_char(&length);
            }
        } else if (c == 4 && length == 0) {
            break;
        } else if (!isprint(c)) {
            putchar('\a');
        } else {
            if (length == WIDTH) {
                int start = length;

                if (c != ' ') {
                    while (start > 0 && line[start - 1] != ' ') {
                        start--;
                    }
                }

                if (start > 0 && start < length) {
                    int word_length = length - start;

                    while (length > start) {
                        erase_char(&length);
                    }

                    putchar('\n');

                    memmove(line, line + start, word_length);
                    length = word_length;

                    fwrite(line, 1, length, stdout);
                } else {
                    putchar('\n');
                    length = 0;
                }
            }

            line[length++] = c;
            putchar(c);
        }

        fflush(stdout);
    }

    int result = 0;

    if (n == -1) {
        perror("read");
        result = 1;
    }

    if (tcsetattr(STDIN_FILENO, TCSANOW, &old) == -1) {
        perror("tcsetattr");
        result = 1;
    }

    putchar('\n');

    return result;
}