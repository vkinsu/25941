#define _POSIX_C_SOURCE 200809L

#include <stdio.h>
#include <string.h>
#include <sys/types.h>
#include <unistd.h>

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
    printf("parent runs without waiting\n");
    return 0;
}
