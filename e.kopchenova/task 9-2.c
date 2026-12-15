#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <string.h>
#include <unistd.h>
#include <sys/wait.h>
#include <errno.h>

int main(int argc, char **argv){
    if (argc!=2||!argv[1][0]||strcmp(argv[1],"-")==0){
        fputs("expected a file path (use ./- for a file named -)\n",stderr);
        return 1;
    }
    pid_t child=fork();
    if (child<0){
        perror("fork");
        return 1;
    }
    if (!child){
        execlp("cat", "cat", "--", argv[1], (char *)NULL);
        perror("cat");
        _exit(127);
    }
    printf("parent waits for cat\n");
    fflush(stdout);
    int status;
    pid_t result;
    do {
        result=waitpid(child, &status, 0);
    } while (result<0&&errno==EINTR);
    if (result<0){
        perror("waitpid");
        return 1;
    }
    printf("cat has finished\n");
    return WIFEXITED(status)&&WEXITSTATUS(status)==0?0:1;
}
