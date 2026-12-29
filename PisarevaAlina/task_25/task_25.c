#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <ctype.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>

int main(void) {
    int fd[2];
    pid_t pid;
    char buf[256];
    ssize_t n;

    if (pipe(fd) == -1) {
        perror("pipe");
        exit(1);
    }

    pid = fork();
    if (pid == -1) {
        perror("fork");
        exit(1);
    }

    if (pid == 0) {
        close(fd[1]);

        while ((n = read(fd[0], buf, sizeof(buf) - 1)) > 0) {
            buf[n] = '\0';
            for (ssize_t i = 0; i < n; i++) {
                buf[i] = (char)toupper((unsigned char)buf[i]);
            }
            printf("%s", buf);
        }

        close(fd[0]);
        exit(0);
    } else {
        close(fd[0]);

        const char *text = "Hello, Solaris! This is a Pipe Test 123.\n";
        write(fd[1], text, strlen(text));

        close(fd[1]);
        wait(NULL);
    }

    return 0;
}
