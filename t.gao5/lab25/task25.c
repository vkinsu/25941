#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <ctype.h>
#include <string.h>
#include <sys/wait.h>

int main(void)
{
    int fd[2];

    // 创建管道
    if (pipe(fd) == -1) {
        perror("pipe");
        return 1;
    }

    // 创建子进程
    pid_t pid = fork();

    if (pid == -1) {
        perror("fork");
        return 1;
    }

    if (pid == 0) {
        // 子进程负责读取管道
        close(fd[1]);

        char buffer[256];
        ssize_t n;

        while ((n = read(fd[0], buffer, sizeof(buffer))) > 0) {

            // 将读取到的字符转换为大写
            for (ssize_t i = 0; i < n; i++) {
                buffer[i] = (char)toupper((unsigned char)buffer[i]);
            }

            // 输出转换后的字符串
            ssize_t written = 0;

            while (written < n) {
                ssize_t result = write(STDOUT_FILENO,
                                       buffer + written,
                                       n - written);

                if (result == -1) {
                    perror("write");
                    close(fd[0]);
                    exit(1);
                }

                written += result;
            }
        }

        if (n == -1) {
            perror("read");
            close(fd[0]);
            exit(1);
        }

        close(fd[0]);
        exit(0);

    } else {
        // 父进程负责向管道写入
        close(fd[0]);

        const char *message = "Hello World! This is a Pipe Example.\n";

        // 获取字符串的实际长度
        size_t length = strlen(message);
        size_t written = 0;

        // 将完整字符串写入管道
        while (written < length) {
            ssize_t result = write(fd[1],
                                   message + written,
                                   length - written);

            if (result == -1) {
                perror("write");
                close(fd[1]);
                waitpid(pid, NULL, 0);
                return 1;
            }

            written += result;
        }

        close(fd[1]);

        // 等待子进程结束
        waitpid(pid, NULL, 0);
    }

    return 0;
}
