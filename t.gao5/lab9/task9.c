#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/wait.h>

int main(int argc, char *argv[])
{
    pid_t pid;

    if (argc != 2) {
        printf("Использование: %s имя_файла\n", argv[0]);
        return 1;
    }

    pid = fork();

    if (pid < 0) {
        perror("Ошибка fork");
        return 1;
    }

    if (pid == 0) {
        // 子进程：执行 cat 命令
        execlp("cat", "cat", argv[1], (char *)NULL);

        perror("Ошибка execlp");
        _exit(1);
    } else {
        // 父进程：输出第一条信息
        printf("Родительский процесс: дочерний процесс создан.\n");
        fflush(stdout);

        // 等待子进程结束
        if (waitpid(pid, NULL, 0) == -1) {
            perror("Ошибка waitpid");
            return 1;
        }

        // 子进程结束后输出最后一条信息
        printf("Родительский процесс: дочерний процесс завершился.\n");
    }

    return 0;
}
