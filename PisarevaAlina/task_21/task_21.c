#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>

volatile sig_atomic_t sigint_count = 0;

void handle_sigint(int sig) {
    write(STDERR_FILENO, "\a", 1);
    sigint_count++;
}

void handle_sigquit(int sig) {
    char msg[100];
    int len = snprintf(msg, sizeof(msg), "\nПолучено SIGINT сигналов: %d\nЗавершение работы.\n", sigint_count);
    write(STDOUT_FILENO, msg, len);
    _exit(0);
}

int main() {
    struct sigaction sa_int, sa_quit;

    sa_int.sa_handler = handle_sigint;
    sigemptyset(&sa_int.sa_mask);
    sa_int.sa_flags = 0;

    if (sigaction(SIGINT, &sa_int, NULL) == -1) {
        perror("sigaction SIGINT");
        exit(1);
    }

    sa_quit.sa_handler = handle_sigquit;
    sigemptyset(&sa_quit.sa_mask);
    sa_quit.sa_flags = 0;

    if (sigaction(SIGQUIT, &sa_quit, NULL) == -1) {
        perror("sigaction SIGQUIT");
        exit(2);
    }

    printf("Программа запущена. Ctrl-C — звук, Ctrl-\\ — выход.\n");
    fflush(stdout);

    while (1) {
        pause();
    }

    return 0;
}
