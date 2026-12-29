#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <assert.h>

int main(void) {
    int fd[2];
    assert(pipe(fd) != -1 && "pipe");
    pid_t pid = fork();
    assert(pid != -1 && "fork");

    // child process
    if (pid == 0) {
        close(fd[1]);
        char buf[101];
        ssize_t n;
        while((n = read(fd[0], buf, 101)) > 0) {
            if (n > 0) {
                int i;
                for (i = 0; i < n; i++)
                    buf[i] = toupper(buf[i]);
                fwrite(buf, 1, n, stdout);
            }
        }   
        close(fd[0]);
        _exit(0);
    } 
    // parent process
    else {
        close(fd[0]);

        FILE *input = fopen("poem", "rb");
        char buf[101];
        int count;
        while ((count = fread(buf, 1, 100, input)) > 0)
            write(fd[1], buf, count);
        close(fd[1]);
        wait(NULL);
    }

    return 0;
}
