#define _POSIX_C_SOURCE 199309L

#include <stdio.h>
#include <signal.h>
#include <termios.h>
#include <unistd.h>

static volatile sig_atomic_t count = 0;
static volatile sig_atomic_t finished = 0;

static void handle(int sig) {
    if (sig == SIGINT) {
        (void)write(STDOUT_FILENO, "\a", 1);
        count++;
    } else if (sig == SIGQUIT) {
        finished = 1;
    }
}

int main(void) {
    struct termios old, mode;
    struct sigaction action;
    sigset_t blocked, oldmask;

    if (tcgetattr(STDIN_FILENO, &old) == -1) {
        perror("tcgetattr");
        return 1;
    }

    sigemptyset(&blocked);
    sigaddset(&blocked, SIGINT);
    sigaddset(&blocked, SIGQUIT);
    if (sigprocmask(SIG_BLOCK, &blocked, &oldmask) == -1) {
        perror("sigprocmask");
        return 1;
    }

    sigemptyset(&action.sa_mask);
    action.sa_flags = 0;
    action.sa_handler = handle;

    if (sigaction(SIGINT, &action, NULL) == -1 ||
        sigaction(SIGQUIT, &action, NULL) == -1) {
        perror("sigaction");
        return 1;
    }

    action.sa_handler = SIG_IGN;
    if (sigaction(SIGTSTP, &action, NULL) == -1) {
        perror("sigaction SIGTSTP");
        return 1;
    }

    mode = old;
    mode.c_lflag &= ~(ECHO | ECHONL | ICANON | IEXTEN);
    mode.c_lflag |= ISIG;
    mode.c_iflag &= ~IXON;

    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &mode) == -1) {
        perror("tcsetattr");
        return 1;
    }

    while (!finished)
        sigsuspend(&oldmask);

    if (tcsetattr(STDIN_FILENO, TCSAFLUSH, &old) == -1) {
        perror("restore terminal");
        return 1;
    }

    printf("\nbeeped %d times\n", (int)count);
    return 0;
} 
