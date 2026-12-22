#include <stdio.h>
#include <termios.h>
#include <assert.h>
#include <unistd.h>
#include <ctype.h>
#include <stdlib.h>

#define LINE_WIDTH 40
#define MAX_INPUT 1024

char CTRL_G = '\007';
char CTRL_W = '\027';

void erase(int times) {
    for (int i = 0; i < times; i++) {
        write(STDOUT_FILENO, "\b", 1);
        write(STDOUT_FILENO, " ", 1);
        write(STDOUT_FILENO, "\b", 1);
    }
}

typedef struct {
    char tstr[MAX_INPUT];
    int size;
    int column;       // Текущий столбец на экране
    int word_start;   // Индекс начала текущего слова
    int after_space;  // Был ли перед текущим символом пробел
} t_tstring;

void put_char(t_tstring *str, char c) {
    if (str->size >= MAX_INPUT) {
        write(STDOUT_FILENO, "\007", 1);
        return;
    }

    if (c == ' ') {
        if (str->column < LINE_WIDTH) {
            str->tstr[str->size++] = c;
            write(STDOUT_FILENO, &c, 1);
            str->column++;
        }

        str->after_space = 1;
        return;
    }

    if (str->size == 0 || str->after_space) {
        str->word_start = str->size;
    }

    str->after_space = 0;

    int word_len = str->size - str->word_start;

    if (str->column >= LINE_WIDTH) {
        if (word_len > 0 && word_len < LINE_WIDTH) {
            erase(word_len);

            write(STDOUT_FILENO, "\r\n", 2);

            write(STDOUT_FILENO,
                  str->tstr + str->word_start,
                  word_len);

            str->column = word_len;
        } else {
            write(STDOUT_FILENO, "\r\n", 2);
            str->column = 0;
            str->word_start = str->size;
        }
    }
    str->tstr[str->size++] = c;
    write(STDOUT_FILENO, &c, 1);
    str->column++;
}

struct termios t_attr_backup;
void backup_t_settings() {
    tcsetattr(STDIN_FILENO, TCSANOW, &t_attr_backup);
}


int main() {
    struct termios t_attr;
    assert(!tcgetattr(STDIN_FILENO, &t_attr));
    t_attr_backup = t_attr;
    t_attr.c_lflag &= ~(ECHO | ICANON);
    t_attr.c_iflag &= ~IXON;

    t_attr.c_cc[VMIN] = 1;
    t_attr.c_cc[VTIME] = 0;
    assert(!tcsetattr(STDIN_FILENO, TCSANOW, &t_attr));
    atexit(backup_t_settings);

    t_tstring str = {.size = 0};
    unsigned char c;

    while (read(STDIN_FILENO, &c, 1) > 0) {
        if (c == t_attr.c_cc[VERASE] && str.size > 0) {     // ERASE
            str.size--;
            erase(1);
            continue;
        } else if (c == t_attr.c_cc[VKILL]) { // KILL
            erase(str.size);
            str.size = 0;
            continue;
        } else if (c == CTRL_W) {           // CTRL_W
            while (str.size != 0 && str.tstr[str.size - 1] == ' ') {
                erase(1);
                str.size--;
            }
            while (str.size != 0 && str.tstr[str.size - 1] != ' ') {
                erase(1);
                str.size--;
            }
            continue;
        } else if (c == t_attr.c_cc[VEOF] && str.size == 0) { // CTRL_D
            break;
            continue;
        } else if (!isprint(c)) {
            write(STDOUT_FILENO, &CTRL_G, 1);
            continue;
        } 

        put_char(&str, c);
    }
}