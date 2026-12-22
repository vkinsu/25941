#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>
int main(void) {
  int fds[2];
  if (pipe(fds) == -1) {
    perror("pipe");
    return 1;
  }

  pid_t pid = fork();
  if (pid == -1) {
    perror("fork");
    return 1;
  }

  if (pid == 0) {
    close(fds[0]);

    const char *text = "xoooy!\n"
                       "xozain lesa\n"
                       "Vsa life - spektarly, i`m v ney - akter\n";

    ssize_t n = write(fds[1], text, strlen(text));
    if (n == -1) {
      perror("write");
      _exit(1);
    }

    close(fds[1]);
    _exit(0);
  }

  close(fds[1]);

  char buf[4096];
  ssize_t n;
  while ((n = read(fds[0], buf, sizeof(buf))) > 0) {
    for (ssize_t i = 0; i < n; i++) {
      buf[i] = (char)toupper((unsigned char)buf[i]);
    }
    if (write(STDOUT_FILENO, buf, (size_t)n) == -1) {
      perror("write stdout");
      break;
    }
  }
  if (n == -1)
    perror("read");

  close(fds[0]);

  int status;
  if (waitpid(pid, &status, 0) == -1)
    perror("waitpid");

  return 0;
}
