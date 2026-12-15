#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <signal.h>
#include <errno.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>

void fail(const char *msg)
{
    perror(msg);
    exit(1);
}

int main(int argc, char *argv[])
{
    struct sockaddr_un addr = {0};
    char buf[1024];
    int fd;
    ssize_t n, sent, k;

    if (argc != 2 || argv[1][0] == '\0' ||
        strlen(argv[1]) >= sizeof(addr.sun_path)) {
        fprintf(stderr, "usage: %s socket_path\n", argv[0]);
        return 1;
    }

    addr.sun_family = AF_UNIX;
    strcpy(addr.sun_path, argv[1]);
    fd = socket(AF_UNIX, SOCK_STREAM, 0);
    if (fd == -1)
        fail("socket");
    if (connect(fd, (struct sockaddr *)&addr,
                sizeof(addr.sun_family) + strlen(addr.sun_path)) == -1)
        fail("connect");

    if (signal(SIGPIPE, SIG_IGN) == SIG_ERR)
        fail("signal");

    while ((n = read(STDIN_FILENO, buf, sizeof(buf))) > 0) {
        sent = 0;
        while (sent < n) {
            k = write(fd, buf + sent, n - sent);
            if (k == -1 && errno == EINTR)
                continue;
            if (k <= 0) {
                if (k == 0)
                    errno = EIO;
                fail("write");
            }
            sent += k;
        }
    }
    if (n == -1)
        fail("read");

    close(fd);
    return 0;
}
