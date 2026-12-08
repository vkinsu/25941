#define _POSIX_C_SOURCE 200809L 
#include <stdio.h> 
#include <signal.h>

int main(void){ 
    sigset_t set; //набор ожидаемых сигналов
    sigemptyset(&set);
    sigaddset(&set, SIGINT);
    sigaddset(&set, SIGQUIT); //
    if (sigprocmask(SIG_BLOCK, &set, NULL) < 0){
        return 1;
    }
    unsigned long count=0;
    for (;;){ 
        int sig; 
        if (sigwait(&set, &sig)){
            return 1;
        }
        if (sig == SIGQUIT){
            break; 
        }
        putchar('\a');
        fflush(stdout);
        count++; 
    }
    printf("\nbeeps: %lu\n", count); 
    return 0;
}
