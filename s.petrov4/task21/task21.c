#define _POSIX_C_SOURCE 200809L

#include <errno.h>
#include <inttypes.h>
#include <signal.h>
#include <stdio.h>

int main(void)
{
    sigset_t signals;
    sigemptyset(&signals);
    sigaddset(&signals, SIGINT);
    sigaddset(&signals, SIGQUIT);

    /* Блокируем оба сигнала, чтобы получать их через sigwait. */
    if (sigprocmask(SIG_BLOCK, &signals, NULL) == -1) {
        perror("sigprocmask");
        return 1;
    }

    /* Сбрасываем игнорирование, если оно унаследовано от оболочки. */
    struct sigaction action = {0};
    action.sa_handler = SIG_DFL;
    sigemptyset(&action.sa_mask);
    if (sigaction(SIGINT, &action, NULL) == -1 ||
        sigaction(SIGQUIT, &action, NULL) == -1) {
        perror("sigaction");
        return 1;
    }

    uintmax_t beeps = 0;
    for (;;) {
        int received;
        int error = sigwait(&signals, &received);
        if (error != 0) {
            errno = error;
            perror("sigwait");
            return 1;
        }
        if (received == SIGQUIT) {
            break;
        }

        if (putchar('\a') == EOF || fflush(stdout) == EOF) {
            perror("stdout");
            return 1;
        }
        ++beeps;
    }

    if (printf("\nBeeps: %" PRIuMAX "\n", beeps) < 0 ||
        fflush(stdout) == EOF) {
        perror("stdout");
        return 1;
    }
    return 0;
}
