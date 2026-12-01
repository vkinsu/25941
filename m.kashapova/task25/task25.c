#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <sys/types.h>
#include <sys/wait.h>

int main() {
    int fd[2];
    pid_t pid;

    char text[] = "Hello Solaris! PrOgRaMmInG in C";
    char buffer[256];
    int n;

    //создаем канал
    if (pipe(fd) == -1) {
        perror("pipe");
        return 1;
    }

    //создаем процесс
    pid = fork();

    if (pid == -1) {
        perror("fork");
        return 1;
    }

    //дочерний процесс
    if (pid == 0) {
        close(fd[1]);

        while ((n = read(fd[0], buffer, sizeof(buffer))) > 0) {
            for (int i = 0; i < n; i++) {
                buffer[i] = toupper((unsigned char)buffer[i]);
            }

            write(STDOUT_FILENO, buffer, n);
        }

        close(fd[0]);
        exit(0);
    }

    //родительский процесс
    else {
        close(fd[0]);

        write(fd[1], text, strlen(text));

        close(fd[1]);

        wait(NULL);
    }

    return 0;
}
