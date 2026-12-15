#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <termios.h>
#include <ctype.h>
#include <string.h>

#define MAX_WIDTH 40

int main(void)
{
    struct termios old_options, new_options;
    char *line;
    size_t length = 0;
    size_t capacity = 128;
    size_t old_rows = 1;
    ssize_t n;
    char ch;

    // 获取原来的终端配置
    if (tcgetattr(STDIN_FILENO, &old_options) == -1) {
        perror("tcgetattr");
        return 1;
    }

    // 保存 ERASE 和 KILL 字符
    char erase_char = old_options.c_cc[VERASE];
    char kill_char = old_options.c_cc[VKILL];

    // 创建新的终端配置
    new_options = old_options;

    // 关闭回显和规范模式
    new_options.c_lflag &= ~(ECHO | ICANON);

    // 每次读取一个字符 
    new_options.c_cc[VMIN] = 1;
    new_options.c_cc[VTIME] = 0;

    if (tcsetattr(STDIN_FILENO, TCSANOW, &new_options) == -1) {
        perror("tcsetattr");
        return 1;
    }

    line = malloc(capacity);
    if (line == NULL) {
        tcsetattr(STDIN_FILENO, TCSANOW, &old_options);
        return 1;
    }

    while (1) {
        // 取一个字符
        n = read(STDIN_FILENO, &ch, 1);

        if (n <= 0) {
            break;
        }

        // CTRL-D：当前行为空时退出
        if (ch == 4) {
            if (length == 0) {
                break;
            } else {
                write(STDOUT_FILENO, "\a", 1);
                continue;
            }
        }

        // ERASE：删除最后一个字符
        if (ch == erase_char) {
            if (length > 0) {
                length--;
            }
        }

        // KILL：删除整行
        else if (ch == kill_char) {
            length = 0;
        }

        // CTRL-W：删除最后一个单词及其后的空格
        else if (ch == 23) {
            while (length > 0 && line[length - 1] == ' ') {
                length--;
            }

            while (length > 0 && line[length - 1] != ' ') {
                length--;
            }
        }

        // 可打印字符：加入缓冲区
        else if (isprint((unsigned char)ch)) {
            if (length == capacity) {
                capacity *= 2;
                char *temp = realloc(line, capacity);

                if (temp == NULL) {
                    break;
                }

                line = temp;
            }

            line[length++] = ch;
        }

        // 其他不可打印字符：发出提示音
        else {
            write(STDOUT_FILENO, "\a", 1);
            continue;
        }

        // 清除之前显示的内容，然后重新显示当前输入内容。

        char escape[32];

        // 移动到之前显示内容的第一行
        if (old_rows > 1) {
            snprintf(escape, sizeof(escape),
                     "\033[%zuA\r", old_rows - 1);
            write(STDOUT_FILENO, escape, strlen(escape));
        } else {
            write(STDOUT_FILENO, "\r", 1);
        }

        // 清除之前显示的所有行
        for (size_t i = 0; i < old_rows; i++) {
            write(STDOUT_FILENO, "\033[2K", 4);

            if (i + 1 < old_rows) {
                write(STDOUT_FILENO, "\033[1B\r", 5);
            }
        }

        // 返回第一行
        if (old_rows > 1) {
            snprintf(escape, sizeof(escape),
                     "\033[%zuA\r", old_rows - 1);
            write(STDOUT_FILENO, escape, strlen(escape));
        } else {
            write(STDOUT_FILENO, "\r", 1);
        }

        // 重新显示输入内容，按单词进行换行
        size_t col = 0;
        old_rows = 1;

        for (size_t i = 0; i < length;) {
            if (line[i] == ' ') {
                if (col == MAX_WIDTH) {
                    write(STDOUT_FILENO, "\r\n", 2);
                    col = 0;
                    old_rows++;
                }

                write(STDOUT_FILENO, &line[i], 1);
                col++;
                i++;
            } else {
                size_t start = i;

                while (i < length && line[i] != ' ') {
                    i++;
                }

                size_t word_length = i - start;

                if (col > 0 && col + word_length > MAX_WIDTH) {
                    write(STDOUT_FILENO, "\r\n", 2);
                    col = 0;
                    old_rows++;
                }

                for (size_t j = start; j < i; j++) {
                    if (col == MAX_WIDTH) {
                        write(STDOUT_FILENO, "\r\n", 2);
                        col = 0;
                        old_rows++;
                    }

                    write(STDOUT_FILENO, &line[j], 1);
                    col++;
                }
            }
        }
    }

    // 释放缓冲区
    free(line);

    // 恢复原来的终端配置
    tcsetattr(STDIN_FILENO, TCSANOW, &old_options);

    write(STDOUT_FILENO, "\r\n", 2);

    return 0;
}
