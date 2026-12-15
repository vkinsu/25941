#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#define SOCKET_PATH "/tmp/socket_abraun"

int main() 
{
    int client_fd;
    struct sockaddr_un addr;
    const char *text = "Hello! This is a test message.";
    client_fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (client_fd == -1) {
        perror("socket");
        exit(1);
    }
    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCKET_PATH, sizeof(addr.sun_path) - 1);
    if (connect(client_fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("connect");
        close(client_fd);
        exit(1);
    }
    printf("Клиент подключен. Отправляем текст:\n%s\n", text);
    write(client_fd, text, strlen(text));
    close(client_fd);
    printf("Клиент завершил работу.\n");
    return 0;
}