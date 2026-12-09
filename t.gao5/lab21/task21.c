#include <stdio.h>
#include <signal.h>
#include <unistd.h>

volatile sig_atomic_t count = 0;
volatile sig_atomic_t finished = 0;

void handle_sigint(int sig)
{
    write(STDOUT_FILENO, "\a", 1);
    count++;
}

void handle_sigquit(int sig)
{
    finished = 1;
}

int main(void)
{
    struct sigaction sa;

    sigemptyset(&sa.sa_mask);
    sa.sa_flags = 0;

    sa.sa_handler = handle_sigint;
    sigaction(SIGINT, &sa, NULL);

    sa.sa_handler = handle_sigquit;
    sigaction(SIGQUIT, &sa, NULL);

    while (!finished) {
        pause();
    }

    printf("\nЗвуковой сигнал прозвучал %d раз.\n", (int)count);

    return 0;
}
