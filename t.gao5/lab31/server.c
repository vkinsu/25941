#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <string.h>
#include <errno.h>
#include <ctype.h>
#include <fcntl.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <sys/select.h>

#define SOCKET_PATH "/tmp/task30_socket"
#define BUFFER_SIZE 1024

// 将客户端 socket 设置为非阻塞模式
int set_nonblocking(int fd)
{
    int flags = fcntl(fd, F_GETFL, 0);

    if (flags == -1) {
        return -1;
    }

    return fcntl(fd, F_SETFL, flags | O_NONBLOCK);
}

// 确保所有数据都写入标准输出
int write_all(int fd, const char *buffer, size_t size)
{
    size_t total = 0;
    ssize_t written;

    while (total < size) {
        written = write(fd, buffer + total, size - total);

        if (written == -1) {
            if (errno == EINTR) {
                continue;
            }
            return -1;
        }

        if (written == 0) {
            return -1;
        }

        total += (size_t)written;
    }

    return 0;
}

int main(void)
{
    int server_fd;
    int client_fd;
    int max_fd;
    int i;
    int ready;

    fd_set active_fds;
    fd_set read_fds;

    struct sockaddr_un address;
    struct sockaddr_un client_address;
    socklen_t address_len;

    char buffer[BUFFER_SIZE];
    ssize_t bytes_read;
    ssize_t j;

    server_fd = socket(AF_UNIX, SOCK_STREAM, 0);

    if (server_fd == -1) {
        perror("socket");
        return 1;
    }

    if (server_fd >= FD_SETSIZE) {
        fprintf(stderr, "Socket descriptor exceeds FD_SETSIZE\n");
        close(server_fd);
        return 1;
    }

    memset(&address, 0, sizeof(address));
    address.sun_family = AF_UNIX;
    strcpy(address.sun_path, SOCKET_PATH);

    unlink(SOCKET_PATH);

    if (bind(server_fd, (struct sockaddr *)&address,
             sizeof(address)) == -1) {
        perror("bind");
        close(server_fd);
        return 1;
    }

    if (listen(server_fd, 10) == -1) {
        perror("listen");
        close(server_fd);
        unlink(SOCKET_PATH);
        return 1;
    }

    // 监听 socket 和所有客户端 socket 都加入监视集合
    FD_ZERO(&active_fds);
    FD_SET(server_fd, &active_fds);

    max_fd = server_fd;

    while (1) {
        // select() 会修改 read_fds，因此每轮都从 active_fds 复制
        read_fds = active_fds;

        ready = select(max_fd + 1, &read_fds, NULL, NULL, NULL);

        if (ready == -1) {
            if (errno == EINTR) {
                continue;
            }

            perror("select");
            break;
        }

        for (i = 0; i <= max_fd; i++) {
            if (!FD_ISSET(i, &read_fds)) {
                continue;
            }

            // 监听 socket 就绪，说明有新的客户端连接 
            if (i == server_fd) {
                address_len = sizeof(client_address);

                client_fd = accept(
                    server_fd,
                    (struct sockaddr *)&client_address,
                    &address_len
                );

                if (client_fd == -1) {
                    if (errno != EINTR) {
                        perror("accept");
                    }
                    continue;
                }

                if (client_fd >= FD_SETSIZE) {
                    close(client_fd);
                    continue;
                }

                if (set_nonblocking(client_fd) == -1) {
                    perror("fcntl");
                    close(client_fd);
                    continue;
                }

                FD_SET(client_fd, &active_fds);

                if (client_fd > max_fd) {
                    max_fd = client_fd;
                }
            } else {
                // 客户端 socket 就绪，只读取当前已经到达的数据 
                bytes_read = read(i, buffer, sizeof(buffer));

                if (bytes_read == -1) {
                    if (errno == EINTR ||
                        errno == EAGAIN ||
                        errno == EWOULDBLOCK) {
                        continue;
                    }

                    perror("read");
                    close(i);
                    FD_CLR(i, &active_fds);
                    continue;
                }

                // 客户端关闭连接 
                if (bytes_read == 0) {
                    close(i);
                    FD_CLR(i, &active_fds);
                    continue;
                }

                // 将接收到的字符转换为大写
                for (j = 0; j < bytes_read; j++) {
                    buffer[j] = (char)toupper((unsigned char)buffer[j]);
                }

                if (write_all(STDOUT_FILENO, buffer,
                              (size_t)bytes_read) == -1) {
                    perror("write");
                    goto cleanup;
                }
            }
        }
    }

cleanup:
    for (i = 0; i <= max_fd; i++) {
        if (i != server_fd && FD_ISSET(i, &active_fds)) {
            close(i);
        }
    }

    close(server_fd);
    unlink(SOCKET_PATH);

    return 0;
}