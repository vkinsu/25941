#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("не указано имя файла\n");
        return 1;
    }

    pid_t pid = fork();

    if (pid == -1) {
        perror("ошибка fork");
        return 1;
    }

    if (pid == 0) {
        execlp("cat", "cat", argv[1], NULL);
        perror("ошибка execlp");
        _exit(1);
    } else {
        printf("Родительский процесс работает\n");
        fflush(stdout);

       // waitpid(pid, NULL, 0);

        printf("Дочерний процесс завершился\n");
    }

    return 0;
}
