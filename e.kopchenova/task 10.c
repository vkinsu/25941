#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <unistd.h>
#include <sys/wait.h>
#include <errno.h>

int main(int argc, char **argv){
    if (argc<2||!argv[1][0]){
        fputs("usage: task10 COMMAND [ARG ...]\n",stderr);
        return 1;
    }
    pid_t pid=fork();
    if (pid<0){
        perror("fork");
        return 1;
    }
    if (!pid){
        execvp(argv[1], argv+1);
        int error=errno;
        perror("execvp");
        _exit(error==ENOENT?127:126);
    }
    int status;
    pid_t got;
    do {
        got=waitpid(pid, &status, 0);
    } while (got<0&&errno==EINTR);
    if (got<0){
        perror("waitpid");
        return 1;
    }
    if (WIFEXITED(status)){
        printf("exit code: %d\n", WEXITSTATUS(status));
    } else if (WIFSIGNALED(status)){
        printf("signal: %d\n", WTERMSIG(status));
    }
    return 0;
}
