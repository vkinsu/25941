#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCKET_PATH "/tmp/upper_socket2"
#define CHUNK_SIZE 1024

int main(int argc, char *argv[])
{
    int client_fd;
    struct sockaddr_un addr;
    const char *filename;
    if (argc > 1)
        filename = argv[1];
    else {
        fprintf(stderr, "Использование: %s <файл>\n", argv[0]);
        exit(1);
    }
    int file_fd = open(filename, O_RDONLY);
    if (file_fd == -1) {
        perror("open");
        exit(1);
    }
    client_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (client_fd == -1) {
        perror("socket");
        close(file_fd);
        exit(1);
    }
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);
    if (connect(client_fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("connect");
        close(client_fd);
        close(file_fd);
        exit(1);
    }
    printf("[КЛИЕНТ pid=%d] Подключён. Отправляю файл \"%s\"\n", getpid(), filename);
    fflush(stdout);
    char buffer[CHUNK_SIZE];
    ssize_t n;
    size_t total_sent = 0;
    while ((n = read(file_fd, buffer, sizeof(buffer))) > 0) {
        size_t sent = 0;
        while (sent < (size_t)n) {
            ssize_t w = write(client_fd, buffer + sent, n - sent);
            if (w == -1) {
                perror("write");
                close(client_fd);
                close(file_fd);
                exit(1);
            }
            sent += w;
        }
        total_sent += n;
    }
    printf("[КЛИЕНТ pid=%d] Отправлено %zu байт, закрываю соединение.\n", getpid(), total_sent);
    fflush(stdout);
    close(client_fd);
    close(file_fd);
    return 0;
}