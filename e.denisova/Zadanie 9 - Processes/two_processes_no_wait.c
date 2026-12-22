#include <sys/types.h>
#include <unistd.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    pid_t pid;

    if (argc != 2) {
        fprintf(stderr, "Usage: %s file\n", argv[0]);
        return EXIT_FAILURE;
    }

    pid = fork();
    if (pid < 0) {
        perror("fork");
        return EXIT_FAILURE;
    }
    if (pid == 0) {
        execlp("cat", "cat", argv[1], (char *)0);
        perror("cat");
        _exit(127);
    }

    printf("Parent: child started.\n");
    printf("Parent: finished.\n");
    return EXIT_SUCCESS;
}
