
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/wait.h>

int main(int argc, char *argv[])
{
    pid_t pid;

    if (argc != 2) {
        printf("usage: %s file\n", argv[0]);
        return 1;
    }

    pid = fork();

    if (pid == -1) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {
        execlp("cat", "cat", argv[1], (char *)NULL);
        perror("execlp");
        _exit(1);
    }

    printf("Parent: child started\n");
    fflush(stdout);

    waitpid(pid, NULL, 0);

    printf("Parent: finished\n");

    return 0;
}
