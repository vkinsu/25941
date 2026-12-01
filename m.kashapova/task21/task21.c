
#include <stdio.h>
#include <unistd.h>
#include <signal.h>

volatile sig_atomic_t count = 0;

void handler_int(int sig) {
    count++;
    write(STDOUT_FILENO, "\a", 1);
}

void handler_quit(int sig) {
    printf("\nКоличество сигналов: %d\n", (int)count);
    _exit(0);
}

int main() {
    signal(SIGINT, handler_int);
    signal(SIGQUIT, handler_quit);

    printf("Ctrl-C - звуковой сигнал\n");
    printf("Ctrl-\\ - завершение программы\n");
    fflush(stdout);

    while (1) {
        pause();
    }

    return 0;
}

