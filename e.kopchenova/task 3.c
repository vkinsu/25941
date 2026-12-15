#include <stdio.h>
#include <unistd.h>

static void check(void){
    printf("uid=%lu euid=%lu\n",(unsigned long)getuid(),
           (unsigned long)geteuid());
    fflush(stdout);
    FILE *f=fopen("task 3.txt","r");
    if (!f){
        perror("fopen");
        return;
    }
    if (fclose(f)==EOF){
        perror("fclose");
    } else {
        puts("open ok");
    }
}

int main(void){
    check();
    if (setuid(getuid())==-1){
        perror("setuid");
        return 1;
    }
    check();
    return 0;
}
