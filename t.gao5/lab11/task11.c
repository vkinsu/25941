#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>

extern char **environ;

// 实现 execvpe 函数 
int execvpe(const char *file, char *const argv[], char *const envp[])
{
    char *path = NULL;
    char **p;
    const char *start;
    const char *end;
    char *fullpath;
    size_t dir_len;
    size_t file_len;
    int saved_errno = 0;

    // 如果文件名中包含 /，直接执行
    if (strchr(file, '/') != NULL) {
        execve(file, argv, envp);
        return -1;
    }

    // 从当前环境变量中查找 PATH
    for (p = environ; *p != NULL; p++) {
        if (strncmp(*p, "PATH=", 5) == 0) {
            path = *p + 5;
            break;
        }
    }

    // 如果没有找到 PATH，使用默认目录
    if (path == NULL) {
        path = "/bin:/usr/bin";
    }

    file_len = strlen(file);
    start = path;

    // 依次搜索 PATH 中的目录
    while (1) {
        end = strchr(start, ':');

        if (end != NULL) {
            dir_len = end - start;
        } else {
            dir_len = strlen(start);
        }

        // 拼接目录和文件名
        if (dir_len == 0) {
            fullpath = malloc(file_len + 3);
            sprintf(fullpath, "./%s", file);
        } else {
            fullpath = malloc(dir_len + file_len + 2);
            memcpy(fullpath, start, dir_len);
            fullpath[dir_len] = '/';
            strcpy(fullpath + dir_len + 1, file);
        }

        // 使用指定的环境变量执行程序
        execve(fullpath, argv, envp);

        // 保存执行失败时的错误信息
        if (errno == EACCES) {
            saved_errno = EACCES;
        } else if (errno != ENOENT && errno != ENOTDIR) {
            saved_errno = errno;
        }

        free(fullpath);

        // 如果已经搜索到 PATH 的末尾，则结束
        if (end == NULL) {
            break;
        }

        start = end + 1;
    }

    // 设置最终错误信息
    if (saved_errno != 0) {
        errno = saved_errno;
    } else {
        errno = ENOENT;
    }

    return -1;
}
// 测试 execvpe 函数
int main(int argc, char *argv[])
{
    char *args[] = {argv[0], "test", NULL};
    char *env[] = {"MY_VAR=hello", NULL};

    // 第一次运行时，执行自身并修改环境变量
    if (argc == 1) {
        execvpe(argv[0], args, env);
        perror("execvpe");
        return 1;
    }

    // 第二次运行时，输出新的环境变量
    printf("MY_VAR = %s\n", getenv("MY_VAR"));

    return 0;
}
