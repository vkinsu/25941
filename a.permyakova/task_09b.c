#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>

int main() {
    pid_t pid;

    fflush(stdout);
    pid = fork();

    if (pid == -1) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {
        execlp("cat", "cat", "file.txt", (char *)NULL);
        perror("execlp");
        _exit(1);
    }

    printf("it is from parent process\n");
    printf("hi hi hi hi\n");
    printf("hello hello hello\n");
    fflush(stdout);

    if (waitpid(pid, NULL, 0) == -1) {
        perror("waitpid");
        return 1;
    }

    printf("last line from parent (child has finished)\n");
    return 0;
}
