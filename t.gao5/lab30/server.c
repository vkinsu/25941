#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <ctype.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCKET_PATH "/tmp/task30_socket"

int main(void)
{
    int server_fd;
    int client_fd;
    struct sockaddr_un address;
    char buffer[1024];
    ssize_t bytes_read;

    // 创建 Unix domain socket
    server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd == -1) {
        perror("socket");
        return 1;
    }

    // 删除上一次运行可能留下的 socket 文件
    unlink(SOCKET_PATH);

    // 设置服务器的本地 socket 地址
    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    strcpy(address.sun_path, SOCKET_PATH);

    // 将 socket 绑定到指定路径
    if (bind(server_fd, (struct sockaddr *)&address,
             sizeof(address)) == -1) {
        perror("bind");
        close(server_fd);
        return 1;
    }

    // 开始监听客户端连接
    if (listen(server_fd, 1) == -1) {
        perror("listen");
        close(server_fd);
        unlink(SOCKET_PATH);
        return 1;
    }

    printf("Server is waiting for a client...\n");

    // 等待并接受客户端连接
    client_fd = accept(server_fd, NULL, NULL);
    if (client_fd == -1) {
        perror("accept");
        close(server_fd);
        unlink(SOCKET_PATH);
        return 1;
    }

    // 持续接收客户端发送的数据，直到客户端断开连接
    while (1) {
        bytes_read = read(client_fd, buffer, sizeof(buffer));

        if (bytes_read == -1) {
            if (errno == EINTR) {
                continue;
            }

            perror("read");
            break;
        }

        if (bytes_read == 0) {
            break;
        }

        // 将接收到的所有小写字母转换为大写
        for (ssize_t i = 0; i < bytes_read; i++) {
            buffer[i] = (char)toupper((unsigned char)buffer[i]);
        }

        // 将转换后的文本输出到服务器标准输出
        ssize_t total_written = 0;

        while (total_written < bytes_read) {
            ssize_t n = write(STDOUT_FILENO,
                              buffer + total_written,
                              bytes_read - total_written);

            if (n == -1) {
                if (errno == EINTR) {
                    continue;
                }

                perror("write");
                close(client_fd);
                close(server_fd);
                unlink(SOCKET_PATH);
                return 1;
            }

            total_written += n;
        }
    }

    // 关闭连接并删除 socket 文件
    write(STDOUT_FILENO, "\n", 1);
    close(client_fd);
    close(server_fd);
    unlink(SOCKET_PATH);

    return 0;
}
