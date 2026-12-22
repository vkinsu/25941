#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCKET_PATH "/tmp/task30_socket"

int main(int argc, char *argv[])
{
    int sock_fd;
    struct sockaddr_un address;
    size_t length;
    size_t total_written = 0;

    // 检查是否提供了需要发送的文本
    if (argc != 2) {
        fprintf(stderr, "Usage: %s <text>\n", argv[0]);
        return 1;
    }

    // 创建 Unix domain socket
    sock_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (sock_fd == -1) {
        perror("socket");
        return 1;
    }

    // 设置服务器的 socket 地址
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

    // 获取待发送文本的长度
    length = strlen(argv[1]);

    // 将文本完整发送给服务器
    while (total_written < length) {
        ssize_t n = write(sock_fd,
                          argv[1] + total_written,
                          length - total_written);

        if (n == -1) {
            if (errno == EINTR) {
                continue;
            }

            perror("write");
            close(sock_fd);
            return 1;
        }

        total_written += n;
    }

    // 关闭连接，通知服务器发送结束
    close(sock_fd);

    return 0;
}
