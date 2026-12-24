#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <ctype.h>
#include <errno.h>

#define MAX_LENGTH_TEXT 40

// Запись всех переданных байтов
int write_all(int fd, const char *buffer, size_t length) {
    while (length > 0) {
        ssize_t written = write(fd, buffer, length);

        if (written == -1) {
            if (errno == EINTR)
                continue;

            return -1;
        }

        if (written == 0)
            return -1;

        buffer += written;
        length -= written;
    }

    return 0;
}

int main(void) {
    pid_t pid;
    int fd[2];
    char text[MAX_LENGTH_TEXT];
    ssize_t bytesRead;

    // Создаём программный канал
    if (pipe(fd) == -1) {
        perror("pipe");
        return 1;
    }

    // Создаём дочерний процесс
    pid = fork();

    switch (pid) {
        case -1:
            perror("fork");
            close(fd[0]);
            close(fd[1]);
            return 2;

        case 0:
            // Дочерний процесс

            // Закрываем ненужный конец канала для записи
            close(fd[1]);

            // Читаем данные из программного канала
            while ((bytesRead = read(fd[0], text,
                                     sizeof(text))) > 0) {

                // Переводим символы в верхний регистр
                for (ssize_t i = 0; i < bytesRead; i++) {
                    text[i] = toupper((unsigned char)text[i]);
                }

                // Выводим преобразованный текст
                if (write_all(STDOUT_FILENO, text,
                              bytesRead) == -1) {
                    perror("write");
                    close(fd[0]);
                    return 3;
                }
            }

            // Проверяем результат чтения
            if (bytesRead == -1) {
                perror("read");
                close(fd[0]);
                return 4;
            }

            // Закрываем конец канала для чтения
            close(fd[0]);
            return 0;

        default:
            // Родительский процесс

            // Закрываем ненужный конец канала для чтения
            close(fd[0]);

            printf("Enter text (Ctrl+D to exit):\n");
            fflush(stdout);

            int failed = 0;

            // Читаем текст с клавиатуры
            while ((bytesRead = read(STDIN_FILENO, text,
                                     sizeof(text))) > 0) {

                // Передаём текст дочернему процессу
                if (write_all(fd[1], text, bytesRead) == -1) {
                    perror("write");
                    failed = 1;
                    break;
                }
            }

            if (bytesRead == -1) {
                perror("read");
                failed = 1;
            }

            // Закрываем запись в канал
            close(fd[1]);

            // Ожидаем завершения дочернего процесса
            int status;

            if (waitpid(pid, &status, 0) == -1) {
                perror("waitpid");
                return 5;
            }

            if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
                failed = 1;
            }

            return failed ? 6 : 0;
    }
}