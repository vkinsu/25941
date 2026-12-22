#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <unistd.h>
#include <signal.h>
#include <fcntl.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/file.h>

#define SOCKET_PATH "/tmp/task31_socket"
#define BUFFER_SIZE 1024
#define MAX_CLIENTS 1024

// 保存所有客户端的文件描述符
int clients[MAX_CLIENTS];

// 标记是否收到 SIGIO 信号
volatile sig_atomic_t sigio_received = 0;

// SIGIO 信号处理函数
void handle_sigio(int sig)
{
    (void)sig;
    sigio_received = 1;
}

// 设置套接字为异步、非阻塞模式
int set_async(int fd)
{
    int flags;

    // 指定接收 SIGIO 信号的进程
    if (fcntl(fd, F_SETOWN, getpid()) == -1) {
        return -1;
    }

    // 获取当前文件状态标志
    flags = fcntl(fd, F_GETFL, 0);
    if (flags == -1) {
        return -1;
    }

    // 开启异步 I/O 和非阻塞模式
    if (fcntl(fd, F_SETFL, flags | FNDELAY | FASYNC) == -1) {
        return -1;
    }

    return 0;
}

// 确保将全部数据写入标准输出
int write_all(int fd, const char *buffer, size_t length)
{
    size_t written = 0;

    while (written < length) {
        ssize_t n = write(fd, buffer + written, length - written);

        if (n > 0) {
            written += (size_t)n;
        } else if (n == -1 && errno == EINTR) {
            continue;
        } else {
            return -1;
        }
    }

    return 0;
}

// 关闭客户端连接
void close_client(int index)
{
    close(clients[index]);
    clients[index] = -1;
}

// 每轮只接受一个客户端连接
int accept_client(int server_fd)
{
    int client_fd;
    int i;

    // 接受一个等待连接的客户端
    do {
        client_fd = accept(server_fd, NULL, NULL);
    } while (client_fd == -1 && errno == EINTR);

    if (client_fd == -1) {
        if (errno != EAGAIN && errno != EWOULDBLOCK) {
            perror("accept");
        }

        return 0;
    }

    // 为新客户端开启异步 I/O
    if (set_async(client_fd) == -1) {
        perror("set_async client");
        close(client_fd);
        return 1;
    }

    // 找到空闲位置保存客户端
    for (i = 0; i < MAX_CLIENTS; i++) {
        if (clients[i] == -1) {
            clients[i] = client_fd;
            return 1;
        }
    }

    // 超过客户端数量限制时关闭新连接
    close(client_fd);

    return 1;
}

// 每轮对每个客户端最多读取一块数据
int read_clients(void)
{
    char buffer[BUFFER_SIZE];
    int activity = 0;
    int i;

    for (i = 0; i < MAX_CLIENTS; i++) {
        ssize_t n;

        if (clients[i] == -1) {
            continue;
        }

        // 每个客户端只读取一次，不让某个客户端占用整个循环
        do {
            n = read(clients[i], buffer, sizeof(buffer));
        } while (n == -1 && errno == EINTR);

        if (n > 0) {
            ssize_t j;

            activity = 1;

            // 将接收到的字符转换为大写
            for (j = 0; j < n; j++) {
                buffer[j] = (char)toupper((unsigned char)buffer[j]);
            }

            // 输出当前客户端的数据
            if (write_all(STDOUT_FILENO, buffer, (size_t)n) == -1) {
                perror("write");
                close_client(i);
            }
        } else if (n == 0) {
            // 客户端断开连接
            close_client(i);
            activity = 1;
        } else {
            if (errno == EAGAIN || errno == EWOULDBLOCK) {
                continue;
            }

            // 处理读取错误
            perror("read");
            close_client(i);
            activity = 1;
        }
    }

    return activity;
}

int main(void)
{
    int server_fd;
    struct sockaddr_un address;
    struct sigaction sa;
    sigset_t sigio_set;
    sigset_t old_set;
    sigset_t wait_set;
    int i;
    int activity;

    // 初始化客户端文件描述符数组
    for (i = 0; i < MAX_CLIENTS; i++) {
        clients[i] = -1;
    }

    // 注册 SIGIO 信号处理函数
    memset(&sa, 0, sizeof(sa));
    sa.sa_handler = handle_sigio;
    sigemptyset(&sa.sa_mask);

    if (sigaction(SIGIO, &sa, NULL) == -1) {
        perror("sigaction");
        return 1;
    }

    // 阻塞 SIGIO，防止检查数据和等待信号之间发生竞争
    sigemptyset(&sigio_set);
    sigaddset(&sigio_set, SIGIO);

    if (sigprocmask(SIG_BLOCK, &sigio_set, &old_set) == -1) {
        perror("sigprocmask");
        return 1;
    }

    // 等待信号时解除 SIGIO 的阻塞
    wait_set = old_set;
    sigdelset(&wait_set, SIGIO);

    // 创建 Unix domain socket
    server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd == -1) {
        perror("socket");
        return 1;
    }

    // 设置服务器地址
    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    strcpy(address.sun_path, SOCKET_PATH);

    // 删除可能存在的旧 socket 文件
    unlink(SOCKET_PATH);

    // 绑定服务器地址
    if (bind(server_fd, (struct sockaddr *)&address,
             sizeof(address)) == -1) {
        perror("bind");
        close(server_fd);
        return 1;
    }

    // 开始监听客户端连接
    if (listen(server_fd, 10) == -1) {
        perror("listen");
        close(server_fd);
        unlink(SOCKET_PATH);
        return 1;
    }

    // 设置监听套接字为异步、非阻塞模式
    if (set_async(server_fd) == -1) {
        perror("set_async server");
        close(server_fd);
        unlink(SOCKET_PATH);
        return 1;
    }

    // 主循环：公平地处理所有客户端
    while (1) {
        sigio_received = 0;

        // 只要仍有连接或数据，就继续处理
        do {
            activity = 0;

            // 接受一个新的客户端连接
            if (accept_client(server_fd)) {
                activity = 1;
            }

            // 轮流检查所有客户端的数据
            if (read_clients()) {
                activity = 1;
            }

        } while (activity);

        // 所有套接字都暂时没有事件时等待 SIGIO
        while (!sigio_received) {
            sigsuspend(&wait_set);
        }
    }

    close(server_fd);
    unlink(SOCKET_PATH);

    return 0;
}
