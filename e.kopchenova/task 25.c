#include <stdio.h> 
#include <ctype.h> 
#include <unistd.h>
#include <sys/wait.h> 
#include <sys/types.h>

int main(void){
    int p[2]; 
    if (pipe(p) < 0){ //канал передачи
        perror("pipe");
        return 1;
    }
    pid_t pid=fork(); //читатель канала
    if (pid < 0){
        perror("fork");
        return 1;
    } 
    if (!pid){ 
        close(p[1]);
        unsigned char buf[256];
        ssize_t n;
        while ((n=read(p[0], buf, sizeof buf)) > 0){
            for (ssize_t i=0; i < n; i++){
                putchar(toupper(buf[i])); //выводим текст
            }
        }
        close(p[0]); 
        return n < 0 || fflush(stdout) == EOF; 
    } 
    close(p[0]);
    const char msg[]="meow? Meow,  mEoW!\n";
    int bad=write(p[1], msg, sizeof msg - 1) != (ssize_t)(sizeof msg - 1);
    close(p[1]);
    int status;
    return waitpid(pid, &status, 0) < 0 || bad || !WIFEXITED(status) ||
           WEXITSTATUS(status);
}
