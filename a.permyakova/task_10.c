#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>

int main(int argc, char **argv) {
    if (argc < 2) {
        fprintf(stderr, "usage: %s command [args...]\n", argv[0]);
        return 1;
    }

    pid_t pid = fork();
    if (pid == -1) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {
        execvp(argv[1], &argv[1]);
        perror(argv[1]);
        _exit(1);
    }

    int stat;
    if (wait(&stat) == -1) {
        perror("wait");
        return 1;
    }

    if (WIFEXITED(stat)) {
        printf("%s exited with code %d\n", argv[1], WEXITSTATUS(stat));
        return WEXITSTATUS(stat);
    } else if (WIFSIGNALED(stat)) {
        printf("%s killed by signal %d\n", argv[1], WTERMSIG(stat));
        return 1;
    } else {
        printf("strange...\n");
        return 1;
    }
}
