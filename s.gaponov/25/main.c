#include <ctype.h>
#include <stdio.h>
#include <sys/wait.h>
#include <unistd.h>

int main(void) {
    int fd[2];

    if (pipe(fd) == -1) {
        perror("pipe");
        return 1;
    }

    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        close(fd[0]);
        close(fd[1]);
        return 1;
    }

    unsigned char c;

    if (pid == 0) {
        close(fd[1]);

        ssize_t n;

        while ((n = read(fd[0], &c, 1)) > 0) {
            c = toupper(c);

            if (write(STDOUT_FILENO, &c, 1) == -1) {
                perror("write");
                _exit(1);
            }
        }

        close(fd[0]);

        if (n == -1) {
            perror("read");
            _exit(1);
        }

        _exit(0);
    }

    close(fd[0]);

    ssize_t n;
    int result = 0;

    while ((n = read(STDIN_FILENO, &c, 1)) > 0) {
        if (write(fd[1], &c, 1) == -1) {
            perror("write");
            result = 1;
            break;
        }
    }

    if (n == -1) {
        perror("read");
        result = 1;
    }

    close(fd[1]);

    int status;

    if (waitpid(pid, &status, 0) == -1) {
        perror("waitpid");
        return 1;
    }

    if (!WIFEXITED(status) || WEXITSTATUS(status) != 0) {
        return 1;
    }

    return result;
}