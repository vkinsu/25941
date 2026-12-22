#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <termios.h>
#include <unistd.h>

static volatile sig_atomic_t k = 0;
static volatile sig_atomic_t quit_flag = 0;

static void on_sigint(int sig) {
  k++;
  write(STDOUT_FILENO, "\a", 1);
}

static void on_sigquit(int sig) { quit_flag = 1; }

int main(void) {
  struct termios orig, t;
  int use_termios = (tcgetattr(STDIN_FILENO, &orig) == 0);
  if (use_termios) {
    t = orig;
    t.c_lflag &= ~(ECHOCTL | ECHO);
    tcsetattr(STDIN_FILENO, TCSANOW, &t);
  }

  struct sigaction sa;

  memset(&sa, 0, sizeof(sa));
  sigemptyset(&sa.sa_mask);
  sa.sa_handler = on_sigint;
  sa.sa_flags = 0;
  if (sigaction(SIGINT, &sa, NULL) == -1) {
    perror("sigaction SIGINT");
    if (use_termios)
      tcsetattr(STDIN_FILENO, TCSANOW, &orig);
    return 1;
  }

  memset(&sa, 0, sizeof(sa));
  sigemptyset(&sa.sa_mask);
  sa.sa_handler = on_sigquit;
  sa.sa_flags = 0;
  if (sigaction(SIGQUIT, &sa, NULL) == -1) {
    perror("sigaction SIGQUIT");
    if (use_termios)
      tcsetattr(STDIN_FILENO, TCSANOW, &orig);
    return 1;
  }

  while (!quit_flag)
    pause();

  if (use_termios)
    tcsetattr(STDIN_FILENO, TCSANOW, &orig);

  printf("Signal zvuchal %d raz", k);
  return 0;
}
