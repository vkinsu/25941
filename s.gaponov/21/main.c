#include <signal.h>
#include <stdio.h>
#include <unistd.h>

volatile sig_atomic_t count = 0;
volatile sig_atomic_t finished = 0;

void beep(int sig) {
    (void)sig;
    count++;
    write(STDOUT_FILENO, "\a", 1);
}

void finish(int sig) {
    (void)sig;
    finished = 1;
}

int main(void) {
    sigset_t mask, old;
    sigemptyset(&mask);
    sigaddset(&mask, SIGINT);
    sigaddset(&mask, SIGQUIT);

    if (sigprocmask(SIG_BLOCK, &mask, &old) == -1) {
        perror("sigprocmask");
        return 1;
    }

    struct sigaction sa;
    sa.sa_mask = mask;
    sa.sa_flags = 0;

    sa.sa_handler = beep;
    if (sigaction(SIGINT, &sa, NULL) == -1) {
        perror("sigaction");
        return 1;
    }

    sa.sa_handler = finish;
    if (sigaction(SIGQUIT, &sa, NULL) == -1) {
        perror("sigaction");
        return 1;
    }

    sigdelset(&old, SIGINT);
    sigdelset(&old, SIGQUIT);

    while (!finished) {
        sigsuspend(&old);
    }

    printf("\nNumber of beeps: %d\n", (int)count);

    return 0;
}