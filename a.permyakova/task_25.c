#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
#include <ctype.h>
#include <stdio.h>
#include <string.h>

#define BUFSIZE 256

int main(void)
{
    int fd[2];
    pid_t pid;
    const char data[] = "this wIlL be uppercase\n";

    if (pipe(fd) == -1) {
        perror("pipe");
        return 1;
    }

    pid = fork();
    if (pid == -1) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {
        char buf[BUFSIZE];
        ssize_t r;

        close(fd[1]); 
        while ((r = read(fd[0], buf, sizeof(buf))) > 0) {
            for (ssize_t i = 0; i < r; i++)
                buf[i] = (char)toupper((unsigned char)buf[i]);
            if (write(STDOUT_FILENO, buf, (size_t)r) != r) {
                perror("write to stdout");
                return 1;
            }
        }
        if (r == -1) {
            perror("read from pipe");
            return 1;
        }
        close(fd[0]);
        return 0;
    }

    close(fd[0]);
    if (write(fd[1], data, strlen(data)) != (ssize_t)strlen(data)) {
        perror("write to pipe");
        close(fd[1]);
        return 1;
    }
    close(fd[1]);    

    if (wait(NULL) == -1) {
        perror("wait");
        return 1;
    }
    return 0;
}
