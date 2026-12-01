#include <stdio.h>
#include <stdlib.h>
#include <signal.h>
#include <unistd.h>

volatile sig_atomic_t sigint_count = 0;

void handle_sigint(int signum) {
    (void)signum;
    sigint_count++;
    putchar('\a'); // ctrl-g
    fflush(stdout);
}

void handle_sigquit(int signum) {
    (void)signum;
    printf("\nIT. SIGINT прозвучал %d раз(а).\n", (int)sigint_count);
    exit(0);
}

int main(void) {
    struct sigaction sa_int, sa_quit;

    sa_int.sa_handler = handle_sigint;
    sigemptyset(&sa_int.sa_mask);
    sa_int.sa_flags = 0;
    if (sigaction(SIGINT, &sa_int, NULL) == -1) {
        perror("sigaction SIGINT");
        return 1;
    }

    sa_quit.sa_handler = handle_sigquit;
    sigemptyset(&sa_quit.sa_mask);
    sa_quit.sa_flags = 0;
    if (sigaction(SIGQUIT, &sa_quit, NULL) == -1) {
        perror("sigaction SIGQUIT");
        return 1;
    }

    printf("CTRL-C — звук, CTRL-\\ — выход.\n");

    while (1) {
        char c;
        if (read(STDIN_FILENO, &c, 1) == -1) // прервано сигналом
            continue;
    }

    return 0;
}
