#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

int main(int argc, char *argv[]) {
    pid_t pid;
    int status;
    
    pid = fork();
    
    if (pid < 0) {
        perror("fork failed");
        exit(EXIT_FAILURE);
    }

    if (pid == 0) {
        // Дочерний процесс
        printf("Дочерний процесс (PID: %d): выполняю cat\n", getpid());
        // Вывод cat
        execlp("cat", "cat", "/etc/services", NULL);
        
        perror("execlp failed");
        exit(EXIT_FAILURE);
    } else {
        // Родительский процесс
        printf("Родительский процесс (PID: %d): дочерний PID = %d\n", getpid(), pid);

        printf("Родитель: продолжаю работу параллельно с дочерним процессом\n");
        
        // ожидание завершения дочернего процесса
        waitpid(pid, &status, 0);
        
        if (WIFEXITED(status)) {
            printf("Родитель: дочерний процесс завершился с кодом %d\n", 
                   WEXITSTATUS(status));
        }
        
        printf("Родитель: последняя строка выводится после завершения дочернего процесса\n");
    }
    
    return 0;
}