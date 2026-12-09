#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

int main(int argc, char *argv[])
{
    pid_t pid;
    int status;

    if (argc < 2) {
        printf("Использование: %s команда [аргументы...]\n", argv[0]);
        return 1;
    }

    pid = fork();

    if (pid < 0) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {
        execvp(argv[1], &argv[1]);

        perror("execvp");
        exit(1);
    }

    waitpid(pid, &status, 0);

    if (WIFEXITED(status)) {
        printf("Код завершения: %d\n", WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)) {
        printf("Процесс завершен сигналом: %d\n", WTERMSIG(status));
    }

    return 0;
}
