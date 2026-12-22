#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCKET_PATH "/tmp/task31_socket"
#define BUFFER_SIZE 1024

int main(void)
{
    int sock_fd;
    struct sockaddr_un address;
    char buffer[BUFFER_SIZE];

    // 创建 Unix domain socket
    sock_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (sock_fd == -1) {
        perror("socket");
        return 1;
    }

    // 设置服务器地址
    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    strcpy(address.sun_path, SOCKET_PATH);

    // 连接服务器
    if (connect(sock_fd, (struct sockaddr *)&address,
                sizeof(address)) == -1) {
        perror("connect");
        close(sock_fd);
        return 1;
    }

    // 从标准输入读取数据并发送给服务器
    while (1) {
        ssize_t n = read(STDIN_FILENO, buffer, sizeof(buffer));

        if (n > 0) {
            ssize_t sent = 0;

            // 确保所有数据都发送成功
            while (sent < n) {
                ssize_t result = write(sock_fd, buffer + sent,
                                       (size_t)(n - sent));

                if (result > 0) {
                    sent += result;
                } else if (result == -1 && errno == EINTR) {
                    continue;
                } else {
                    perror("write");
                    close(sock_fd);
                    return 1;
                }
            }
        } else if (n == 0) {
            // 输入结束，关闭连接
            break;
        } else if (errno != EINTR) {
            perror("read");
            close(sock_fd);
            return 1;
        }
    }

    close(sock_fd);

    return 0;
}
