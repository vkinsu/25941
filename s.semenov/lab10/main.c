#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Использование: %s команда [аргументы...]\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    pid_t pid;
    int status;
    
    pid = fork();
    
    if (pid < 0) {
        perror("fork failed");
        exit(EXIT_FAILURE);
    }

    if (pid == 0) {
        // Дочерний процесс
        // Выполнение команды
        execvp(argv[1], &argv[1]);
        
        perror("Ошибка при выполении команды");
        exit(EXIT_FAILURE);
    } else {
        // Родительский процесс
        // ожидание завершения дочернего процесса
        waitpid(pid, &status, 0);
        
        // Анализируем статус завершения
        if (WIFEXITED(status)) {
            int exit_code = WEXITSTATUS(status);
            printf("Код завершения процесса: %d\n", exit_code);
        }
    }
    
    return 0;
}