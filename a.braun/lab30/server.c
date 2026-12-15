#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <sys/socket.h>
#include <sys/un.h>
#define SOCKET_PATH "/tmp/socket_abraun"

int main() 
{
    int server_fd, client_fd;
    struct sockaddr_un addr;
    char buffer[1024];
    ssize_t bytes_read;
    server_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server_fd == -1) {
        perror("socket");
        exit(1);
    }
    unlink(SOCKET_PATH);
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);
    if (bind(server_fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("bind");
        close(server_fd);
        exit(1);
    }
    if (listen(server_fd, 1) == -1) {
        perror("listen");
        close(server_fd);
        exit(1);
    }
    printf("Сервер слушает %s\n", SOCKET_PATH);
    client_fd = accept(server_fd, NULL, NULL);
    if (client_fd == -1) {
        perror("accept");
        close(server_fd);
        exit(1);
    }
    printf("Полученный текст от клиента:\n");
    while ((bytes_read = read(client_fd, buffer, sizeof(buffer))) > 0) {
        for (ssize_t i = 0; i < bytes_read; i++) {
            buffer[i] = toupper((unsigned char)buffer[i]);
        }
        fwrite(buffer, 1, bytes_read, stdout);
    }
    printf("\nСоединение закрыто клиентом. Завершение.\n");
    close(client_fd);
    close(server_fd);
    unlink(SOCKET_PATH);
    return 0;
}