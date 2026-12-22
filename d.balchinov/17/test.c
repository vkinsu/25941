#include <stdio.h>
#include <unistd.h>
#include <termios.h>
#include <ctype.h>


int main(void) {
    struct termios old_settings;
    struct termios new_settings;

    // Получаем текущие настройки
    tcgetattr(STDIN_FILENO, &old_settings);

    new_settings = old_settings;

    // Отключаем канонический режим и эхо
    new_settings.c_lflag &= ~(ICANON | ECHO);

    // Настраиваем чтение
    new_settings.c_cc[VMIN] = 1;
    new_settings.c_cc[VTIME] = 0;

    // Применяем настройки
    tcsetattr(STDIN_FILENO, TCSANOW, &new_settings);

    char c;

    while (read(STDIN_FILENO, &c, 1) > 0) {
        if (c == '\n')
            break;

        write(STDOUT_FILENO, &c, 1);
    }

    // Восстанавливаем настройки
    tcsetattr(STDIN_FILENO, TCSANOW, &old_settings);

    return 0;
}