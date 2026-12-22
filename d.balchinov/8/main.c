#include <signal.h>
#include <stdio.h>
#include <unistd.h>

static volatile sig_atomic_t flag_sigint = 0;
static volatile sig_atomic_t flag_sigquit = 0;

static void handle_sigint(int sig) {
    if (sig == SIGINT)
        flag_sigint = 1;
    else if (sig = SIGQUIT)
        flag_sigquit = 1;
}

int main(void) {
    struct sigaction sa;
    sa.sa_handler = handle_sigint;
    sigemptyset(&sa.sa_mask);
    // Блокируем оба сигнала на время работы обработчика,
    // чтобы один не прервал обработку другого
    sigaddset(&sa.sa_mask, SIGINT);
    sigaddset(&sa.sa_mask, SIGQUIT);
    sa.sa_flags = 0;

    if (sigaction(SIGINT, &sa, NULL) == -1) {
        perror("sigaction SIGINT error");
        return 1;
    }

    if (sigaction(SIGQUIT, &sa, NULL) == -1) {
        perror("sigaction SIGQUIT error");
        return 1;
    }

    int count = 0;

    while (1) {
        sleep(1);
        if (flag_sigint) {
            printf("\a");
            flag_sigint = 0;
            count++;
        }

        if (flag_sigquit) {
            printf("\nSouns count: %d\n", count);
            break;
        }
    }

    return 0;
}