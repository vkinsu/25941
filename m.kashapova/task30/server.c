
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <ctype.h>
#include <string.h>

#define PATH "/tmp/kashapova30.sock"

int main() {
    int server, client;
    struct sockaddr_un addr;
    char buf[1024];
    ssize_t n;

    server = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server == -1) {
        perror("socket");
        return 1;
    }

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strcpy(addr.sun_path, PATH);

    unlink(PATH);

    if (bind(server, (struct sockaddr *)&addr,
             sizeof(addr)) == -1) {
        perror("bind");
        close(server);
        return 1;
    }

    if (listen(server, 5) == -1) {
        perror("listen");
        close(server);
        unlink(PATH);
        return 1;
    }

    printf("Сервер ожидает клиента...\n");
    fflush(stdout);

    client = accept(server, NULL, NULL);
    if (client == -1) {
        perror("accept");
        close(server);
        unlink(PATH);
        return 1;
    }

    printf("Клиент подключился\n");

    while ((n = read(client, buf, sizeof(buf))) > 0) {
        for (ssize_t i = 0; i < n; i++)
            buf[i] = toupper((unsigned char)buf[i]);

        fwrite(buf, 1, n, stdout);
        fflush(stdout);
    }

    close(client);
    close(server);
    unlink(PATH);

    printf("\nКлиент отключился. Сервер завершён.\n");
    return 0;
}

