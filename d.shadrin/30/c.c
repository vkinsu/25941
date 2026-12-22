#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <errno.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCK_PATH "/tmp/upper30.sock"

int main(void) {
    struct sockaddr_un addr;
    memset(&addr, 0, sizeof addr);
    addr.sun_family = AF_UNIX;
    strncpy(addr.sun_path, SOCK_PATH, sizeof(addr.sun_path) - 1);

    int s = -1;
    for (int attempt = 0; ; attempt++) {
        s = socket(AF_UNIX, SOCK_STREAM, 0);
        if (s == -1) { perror("socket"); return 1; }

        if (connect(s, (struct sockaddr *)&addr, sizeof addr) == 0)
            break;

        if (errno != ENOENT && errno != ECONNREFUSED) {
            perror("connect");
            close(s);
            return 1;
        }
        close(s);
        s = -1;
        if (attempt >= 200) {
            fprintf(stderr, "connect: сервер не поднялся за 2 с\n");
            return 1;
        }
        usleep(10000);
    }

    fprintf(stderr, "Подключено. Вводи текст (Ctrl+D — конец ввода):\n");

    char buf[1024];
    while (fgets(buf, sizeof buf, stdin) != NULL) {
        size_t len = strlen(buf);
        size_t sent = 0;
        while (sent < len) {
            ssize_t n = write(s, buf + sent, len - sent);
            if (n == -1) {
                if (errno == EINTR) continue;
                perror("write");
                close(s);
                return 1;
            }
            sent += (size_t)n;
        }
    }

    close(s);
    return 0;
}
