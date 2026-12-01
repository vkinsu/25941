#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <sys/socket.h>
#include <sys/types.h>
#include <sys/un.h>
#include <unistd.h>

int main(void) {
    struct sockaddr_un addr = {0};

    addr.sun_family = AF_UNIX;
    snprintf(addr.sun_path, sizeof(addr.sun_path), "/tmp/os%d-%lu.sock", TASK,
             (unsigned long)getuid());

    int fd = socket(AF_UNIX, SOCK_STREAM, 0);

    if (fd == -1) {
        perror("socket");
        return 1;
    }

    if (connect(fd, (struct sockaddr *)&addr, sizeof(addr)) == -1) {
        perror("connect");
        close(fd);
        return 1;
    }

    signal(SIGPIPE, SIG_IGN);

    char buf[1024];
    ssize_t n;

    while ((n = read(STDIN_FILENO, buf, sizeof(buf))) > 0) {
        ssize_t sent = 0;

        while (sent < n) {
            ssize_t k = write(fd, buf + sent, n - sent);

            if (k == -1 && errno == EINTR) {
                continue;
            }

            if (k <= 0) {
                perror("write");
                close(fd);
                return 1;
            }

            sent += k;
        }
    }

    if (n == -1) {
        perror("read");
    }

    close(fd);
    return n == -1;
}