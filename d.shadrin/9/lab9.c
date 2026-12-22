#include <stdio.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

int main(int args,char** argv)
{
  pid_t a = fork();

  if(a<0)
  {
	  perror("fork");
	  return 1;
  }
  if(a==0)
  {
	execlp("cat","cat",argv[1],NULL);

	perror("execlp");
	_exit(127);
  }
  
  int status;
  printf("Suuuuiiiii!!\n");
  wait(&status);
  if (WIFEXITED(status))
    printf("\nSuuuuuiiiiiii!!!\n");
  return 0;
}
