#include <stdio.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

int main(int argc, char **argv) {
  pid_t a = fork();

  if (a < 0) {
    perror("fork\n");
    return 1;
  }
  if (a == 0) {
    execvp(argv[1], &argv[1]);

    perror("execvp");
    _exit(127);
  }

  int status;
  wait(&status);
  if(WIFEXITED(status)){
	int b = WEXITSTATUS(status);
	printf("Kod zavershenia: %d\n",b);
   }
  else{
	perror("status");
  	return 1;
   }
  return 0;
}
