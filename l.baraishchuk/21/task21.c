#define _POSIX_C_SOURCE 200809L
#include <stdio.h>
#include <signal.h>
#include <unistd.h>

volatile sig_atomic_t count = 0;
volatile sig_atomic_t done = 0;

void handler(int sig)
{
    if (sig == SIGINT) {
        if (write(STDOUT_FILENO, "\a", 1) == 1)
            count++;
    } else if (sig == SIGQUIT) {
        done = 1;
    }
}

int main(void)
{
    struct sigaction sa = {0};
    sigset_t mask, oldmask;

    sigemptyset(&mask);
    sigaddset(&mask, SIGINT);
    sigaddset(&mask, SIGQUIT);

    if (sigprocmask(SIG_BLOCK, &mask, &oldmask) == -1) {
        perror("sigprocmask");
        return 1;
    }

    sa.sa_handler = handler;
    sa.sa_mask = mask;

    if (sigaction(SIGINT, &sa, NULL) == -1 ||
        sigaction(SIGQUIT, &sa, NULL) == -1) {
        perror("sigaction");
        return 1;
    }

    sigdelset(&oldmask, SIGINT);
    sigdelset(&oldmask, SIGQUIT);

    while (!done)
        sigsuspend(&oldmask);

    printf("\nBeeps: %d\n", (int)count);
    return 0;
}
