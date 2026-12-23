#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

#define BELL write(STDOUT_FILENO, "\a", 1)
#define BACKSPACE write(STDOUT_FILENO, "\b \b", 3)

#define MAX_LINE_LENGTH 40
#define CTRL_D 4
#define CTRL_W 23

int main(void) {
    struct termios tty_orig, tty;
    char line[MAX_LINE_LENGTH];
    int pos = 0;
    unsigned char tempChar;
    ssize_t result;

    // Проверяем, является ли stdin терминалом
    if (!isatty(STDIN_FILENO)) {
        fprintf(stderr, "ERROR: stdin is not a terminal\n");
        return 1;
    }

    // Получаем исходные настройки терминала
    if (tcgetattr(STDIN_FILENO, &tty) == -1) {
        perror("tcgetattr");
        return 2;
    }

    tty_orig = tty;

    // Отключаем канонический режим, эхо,
    // обработку сигналов и расширенную обработку
    tty.c_lflag &= ~(ICANON | ISIG | ECHO | IEXTEN);

    // Отключаем программное управление потоком
    tty.c_iflag &= ~(IXON | IXOFF);

    tty.c_cc[VMIN] = 1;
    tty.c_cc[VTIME] = 0;

    // Применяем новые настройки терминала
    if (tcsetattr(STDIN_FILENO, TCSANOW, &tty) == -1) {
        perror("tcsetattr");
        return 3;
    }

    while ((result = read(STDIN_FILENO, &tempChar, 1)) > 0) {

        // CTRL-D: завершение программы на пустой строке
        if (tempChar == CTRL_D) {
            if (pos == 0) {
                break;
            }
        }

        // ERASE: удаление последнего символа
        else if (tempChar == tty_orig.c_cc[VERASE]) {
            if (pos > 0) {
                BACKSPACE;
                pos--;
            }
        }

        // KILL: удаление всей текущей строки
        else if (tempChar == tty_orig.c_cc[VKILL]) {
            while (pos > 0) {
                BACKSPACE;
                pos--;
            }
        }

        // CTRL-W: удаление последнего слова и пробелов
        else if (tempChar == CTRL_W) {

            // Удаляем пробелы после последнего слова
            while (pos > 0 && line[pos - 1] == ' ') {
                BACKSPACE;
                pos--;
            }

            // Удаляем само слово
            while (pos > 0 && line[pos - 1] != ' ') {
                BACKSPACE;
                pos--;
            }
        }

        // Enter: переход на новую строку
        else if (tempChar == '\n' || tempChar == '\r') {
            pos = 0;
            write(STDOUT_FILENO, "\n", 1);
        }

        // Остальные непечатаемые символы
        else if (!isprint(tempChar)) {
            BELL;
        }

        // Обработка печатаемых символов
        else {

            // Проверяем необходимость переноса строки
            if (pos == MAX_LINE_LENGTH) {
                int start = pos;

                // Ищем начало переносимого слова
                if (tempChar != ' ') {
                    while (start > 0 &&
                           line[start - 1] != ' ') {
                        start--;
                    }
                }

                // Если слово можно перенести целиком
                if (start > 0 && start < pos) {

                    // Стираем слово с текущей строки
                    for (int i = start; i < pos; i++) {
                        BACKSPACE;
                    }

                    // Перемещаем слово в начало буфера
                    memmove(line, line + start, pos - start);
                    pos -= start;

                    // Выводим слово на следующей строке
                    write(STDOUT_FILENO, "\n", 1);
                    write(STDOUT_FILENO, line, pos);
                }

                // Если переносить слово не требуется
                // или оно занимает всю строку
                else {
                    write(STDOUT_FILENO, "\n", 1);
                    pos = 0;
                }
            }

            // Отображаем введённый символ
            write(STDOUT_FILENO, &tempChar, 1);

            // Сохраняем символ в буфере
            line[pos++] = tempChar;
        }
    }

    if (result == -1) {
        perror("read");
    }

    // Восстанавливаем исходные настройки терминала
    if (tcsetattr(STDIN_FILENO, TCSANOW, &tty_orig) == -1) {
        perror("tcsetattr");
        return 4;
    }

    return result == -1 ? 5 : 0;
}