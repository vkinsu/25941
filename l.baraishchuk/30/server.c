#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <ctype.h>
#include <signal.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>

static const char *path = NULL;

void fail(const char *msg)
{
    perror(msg);
    if (path != NULL)
        unlink(path);
    exit(1);
}

void stop_server(int sig)
{
    (void)sig;
    unlink(path);
    _exit(0);
}

int main(int argc, char *argv[])
{
    struct sockaddr_un addr = {0};
    unsigned char buf[1024];
    int server, client;
    ssize_t n, i;

    if (argc != 2 || argv[1][0] == '\0' ||
        strlen(argv[1]) >= sizeof(addr.sun_path)) {
        fprintf(stderr, "usage: %s socket_path\n", argv[0]);
        return 1;
    }

    addr.sun_family = AF_UNIX;
    strcpy(addr.sun_path, argv[1]);
    server = socket(AF_UNIX, SOCK_STREAM, 0);
    if (server == -1)
        fail("socket");
    if (bind(server, (struct sockaddr *)&addr,
             sizeof(addr.sun_family) + strlen(addr.sun_path)) == -1)
        fail("bind");

    path = argv[1];
    if (signal(SIGINT, stop_server) == SIG_ERR ||
        signal(SIGTERM, stop_server) == SIG_ERR ||
        signal(SIGPIPE, SIG_IGN) == SIG_ERR)
        fail("signal");
    if (listen(server, 1) == -1)
        fail("listen");

    client = accept(server, NULL, NULL);
    if (client == -1)
        fail("accept");
    close(server);

    while ((n = read(client, buf, sizeof(buf))) > 0) {
        for (i = 0; i < n; i++)
            buf[i] = (unsigned char)toupper(buf[i]);
        if (fwrite(buf, 1, n, stdout) != (size_t)n ||
            fflush(stdout) == EOF)
            fail("output");
    }
    if (n == -1)
        fail("read");

    close(client);
    unlink(path);
    return 0;
}
