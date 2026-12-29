#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <termios.h>
#include <string.h>

#define MAX_COLS 40
#define MAX_ROWS 200
#define BEL '\a'

static struct termios saved_tio;

static void restore_terminal(void) {
    tcsetattr(STDIN_FILENO, TCSANOW, &saved_tio);
}

static void setup_terminal(void) {
    struct termios tio;
    tcgetattr(STDIN_FILENO, &saved_tio);
    atexit(restore_terminal);
    tio = saved_tio;
    tio.c_lflag &= ~(ICANON | ECHO);
    tio.c_cc[VMIN] = 1;
    tio.c_cc[VTIME] = 0;
    tcsetattr(STDIN_FILENO, TCSANOW, &tio);
}

static void put_bel(void) {
    char b = BEL;
    write(STDOUT_FILENO, &b, 1);
}

static char lines[MAX_ROWS][MAX_COLS + 1];
static int lens[MAX_ROWS];
static int nrows = 1;
static int prev_cur_row = 0;

static void redraw(int cur_row, int cur_col) {
    if (prev_cur_row > 0) {
        char buf[16];
        int n = snprintf(buf, sizeof(buf), "\033[%dA", prev_cur_row);
        write(STDOUT_FILENO, buf, n);
    }
    write(STDOUT_FILENO, "\r\033[J", 4);

    for (int r = 0; r < nrows; r++) {
        if (r > 0) write(STDOUT_FILENO, "\r\n", 2);
        if (lens[r] > 0)
            write(STDOUT_FILENO, lines[r], lens[r]);
    }

    write(STDOUT_FILENO, "\r", 1);
    int last = nrows - 1;
    if (last > cur_row) {
        char buf[16];
        int n = snprintf(buf, sizeof(buf), "\033[%dA", last - cur_row);
        write(STDOUT_FILENO, buf, n);
    } else if (last < cur_row) {
        char buf[16];
        int n = snprintf(buf, sizeof(buf), "\033[%dB", cur_row - last);
        write(STDOUT_FILENO, buf, n);
    }
    if (cur_col > 0) {
        char buf[16];
        int n = snprintf(buf, sizeof(buf), "\033[%dC", cur_col);
        write(STDOUT_FILENO, buf, n);
    }

    prev_cur_row = cur_row;
}

static void insert_char(int *cur_row, int *cur_col, char c) {
    int r = *cur_row;
    int col = *cur_col;

    if (lens[r] < MAX_COLS) {
        if (col < lens[r]) {
            memmove(&lines[r][col + 1], &lines[r][col], lens[r] - col);
        }
        lines[r][col] = c;
        lens[r]++;
        lines[r][lens[r]] = '\0';
        (*cur_col)++;
        return;
    }

    int word_start = lens[r];
    while (word_start > 0 && lines[r][word_start - 1] != ' ') word_start--;
    int word_len = lens[r] - word_start;

    if (word_len == 0 || word_len >= MAX_COLS) {
        if (nrows >= MAX_ROWS) { put_bel(); return; }
        for (int i = nrows; i > r + 1; i--) {
            memcpy(lines[i], lines[i - 1], sizeof(lines[i]));
            lens[i] = lens[i - 1];
        }
        nrows++;
        lines[r + 1][0] = c;
        lens[r + 1] = 1;
        lines[r + 1][1] = '\0';
        *cur_row = r + 1;
        *cur_col = 1;
        return;
    }

    if (nrows >= MAX_ROWS) { put_bel(); return; }

    for (int i = nrows; i > r + 1; i--) {
        memcpy(lines[i], lines[i - 1], sizeof(lines[i]));
        lens[i] = lens[i - 1];
    }
    nrows++;

    int newlen = 0;
    for (int i = word_start; i < lens[r]; i++)
        lines[r + 1][newlen++] = lines[r][i];
    lines[r + 1][newlen++] = c;
    lines[r + 1][newlen] = '\0';
    lens[r + 1] = newlen;

    lens[r] = word_start;
    lines[r][lens[r]] = '\0';

    *cur_row = r + 1;
    *cur_col = newlen;
}

static void erase_char(int *cur_row, int *cur_col) {
    int r = *cur_row;
    int col = *cur_col;

    if (col > 0) {
        memmove(&lines[r][col - 1], &lines[r][col], lens[r] - col);
        lens[r]--;
        lines[r][lens[r]] = '\0';
        (*cur_col)--;
        return;
    }

    if (r > 0) {
        *cur_row = r - 1;
        *cur_col = lens[r - 1];
        if (lens[r] == 0 && nrows > 1) {
            for (int i = r; i < nrows - 1; i++) {
                memcpy(lines[i], lines[i + 1], sizeof(lines[i]));
                lens[i] = lens[i + 1];
            }
            nrows--;
        }
    }
}

static void erase_word(int *cur_row, int *cur_col) {
    int r = *cur_row;
    int col = *cur_col;

    while (col > 0 && lines[r][col - 1] == ' ') {
        memmove(&lines[r][col - 1], &lines[r][col], lens[r] - col);
        lens[r]--;
        lines[r][lens[r]] = '\0';
        col--;
    }
    while (col > 0 && lines[r][col - 1] != ' ') {
        memmove(&lines[r][col - 1], &lines[r][col], lens[r] - col);
        lens[r]--;
        lines[r][lens[r]] = '\0';
        col--;
    }
    *cur_col = col;
}

static void kill_line(int *cur_row, int *cur_col) {
    int r = *cur_row;
    lens[r] = 0;
    lines[r][0] = '\0';
    *cur_col = 0;
}

static void consume_escape(void) {
    char c;
    if (read(STDIN_FILENO, &c, 1) != 1) return;

    if (c == '[' || c == 'O') {
        while (read(STDIN_FILENO, &c, 1) == 1) {
            unsigned char uc = (unsigned char)c;
            if (uc >= 0x40 && uc <= 0x7e) break;
        }
    }
}

int main(void) {
    setup_terminal();

    int cur_row = 0, cur_col = 0;
    lines[0][0] = '\0';
    lens[0] = 0;
    nrows = 1;
    prev_cur_row = 0;

    char c;
    while (read(STDIN_FILENO, &c, 1) == 1) {
        if (c == 0x04) {
            if (cur_col == 0) break;
            put_bel();
            continue;
        }

        if (c == 0x1b) {
            consume_escape();
            put_bel();
            continue;
        }

        if (c == 0x7f || c == 0x08) {
            erase_char(&cur_row, &cur_col);
            redraw(cur_row, cur_col);
            continue;
        }

        if (c == 0x15) {
            kill_line(&cur_row, &cur_col);
            redraw(cur_row, cur_col);
            continue;
        }

        if (c == 0x17) {
            erase_word(&cur_row, &cur_col);
            redraw(cur_row, cur_col);
            continue;
        }

        if ((unsigned char)c < 0x20 || (unsigned char)c > 0x7e) {
            put_bel();
            continue;
        }

        insert_char(&cur_row, &cur_col, c);
        redraw(cur_row, cur_col);
    }

    restore_terminal();
    write(STDOUT_FILENO, "\r\n", 2);
    return 0;
}
