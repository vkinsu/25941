#include <ctype.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/socket.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <sys/un.h>
#include <unistd.h>

static struct sockaddr_un addr;

void cleanup(void) { unlink(addr.sun_path); }

void stop(int sig) {
    (void)sig;
    unlink(addr.sun_path);
    _exit(0);
}

int main(void) {
    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "/tmp/os%d-%lu.sock", TASK,
             (unsigned long)getuid());

    int server = socket(AF_UNIX, SOCK_STREAM, 0);

    if (server == -1) {
        perror("socket");
        return 1;
    }

    umask(077);

    if (bind(server, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("bind");
        close(server);
        return 1;
    }

    atexit(cleanup);
    signal(SIGINT, stop);
    signal(SIGTERM, stop);

    if (listen(server, 1) == -1) {
        perror("listen");
        close(server);
        return 1;
    }

    int client = accept(server, NULL, NULL);

    if (client == -1) {
        perror("accept");
        close(server);
        return 1;
    }

    close(server);

    unsigned char buf[1024];
    ssize_t n;

    while ((n = read(client, buf, sizeof(buf))) > 0) {
        for (ssize_t i = 0; i < n; i++) {
            buf[i] = toupper(buf[i]);
        }

        if (fwrite(buf, 1, n, stdout) != (size_t)n || fflush(stdout) == EOF) {
            perror("stdout");
            close(client);
            return 1;
        }
    }

    if (n == -1) {
        perror("read");
    }

    close(client);
    return n == -1;
}