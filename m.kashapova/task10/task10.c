
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>

int main(int argc, char *argv[]) {
    if (argc < 2) {
        printf("не указана команда\n");
        return 1;
    }

    pid_t pid = fork();

    if (pid == -1) {
        perror("ошибка fork");
        return 1;
    }

    if (pid == 0) {
        execvp(argv[1], &argv[1]);
        perror("ошибка execvp");
        _exit(1);
    } else {
        int status;

        if (waitpid(pid, &status, 0) == -1) {
            perror("ошибка waitpid");
            return 1;
        }

        if (WIFEXITED(status)) {
            printf("Код завершения: %d\n", WEXITSTATUS(status));
        }
    }

    return 0;
}

