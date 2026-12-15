
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>
#include <sys/socket.h>
#include <sys/un.h>
#include <string.h>

#define PATH "/tmp/kashapova30.sock"

int main() {
    int sock;
    struct sockaddr_un addr;
    char buf[1024];

    sock = socket(AF_UNIX, SOCK_STREAM, 0);
    if (sock == -1) {
        perror("socket");
        return 1;
    }

    memset(&addr, 0, sizeof(addr));
    addr.sun_family = AF_UNIX;
    strcpy(addr.sun_path, PATH);

    if (connect(sock, (struct sockaddr *)&addr,
                sizeof(addr)) == -1) {
        perror("connect");
        close(sock);
        return 1;
    }

    printf("Подключено. Вводи текст:\n");

    while (fgets(buf, sizeof(buf), stdin) != NULL) {
        size_t len = strlen(buf);
        size_t sent = 0;

        while (sent < len) {
            ssize_t n = write(sock, buf + sent, len - sent);
            if (n <= 0) {
                perror("write");
                close(sock);
                return 1;
            }
            sent += n;
        }
    }

    close(sock);
    return 0;
}

