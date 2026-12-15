#include <stdio.h>
#include <unistd.h>

int main() {
    pid_t pid = fork();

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
    printf("last line from parent\n");
    return 0;
}
