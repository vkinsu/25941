#include <stdio.h>
#include <unistd.h>
#include <ctype.h>
#include <sys/types.h>
#include <sys/wait.h>

int copy_text(int in, int out, int upper)
{
    unsigned char c;
    ssize_t n;

    while ((n = read(in, &c, 1)) > 0) {
        if (upper)
            c = (unsigned char)toupper(c);

        if (write(out, &c, 1) != 1) {
            perror("write");
            return 1;
        }
    }

    if (n == -1) {
        perror("read");
        return 1;
    }

    return 0;
}

int main(void)
{
    int fd[2], status, result;
    pid_t pid;

    if (pipe(fd) == -1) {
        perror("pipe");
        return 1;
    }

    pid = fork();

    if (pid == -1) {
        perror("fork");
        close(fd[0]);
        close(fd[1]);
        return 1;
    }

    if (pid == 0) {
        close(fd[1]);
        result = copy_text(fd[0], STDOUT_FILENO, 1);
        close(fd[0]);
        _exit(result);
    }

    close(fd[0]);
    result = copy_text(STDIN_FILENO, fd[1], 0);
    close(fd[1]);

    if (waitpid(pid, &status, 0) == -1) {
        perror("waitpid");
        return 1;
    }

    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
        return 1;

    return result;
}
