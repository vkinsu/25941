#include "common.h"

static int connect_to_server(void)
{
    struct sockaddr_un address = {0};
    address.sun_family = AF_UNIX;
    strcpy(address.sun_path, SOCKET_PATH);

    for (int attempt = 0; ; ++attempt) {
        int fd = socket(AF_UNIX, SOCK_STREAM, 0);
        if (fd == -1)
            fail("socket");

        if (connect(fd, (struct sockaddr *)&address, sizeof(address)) == 0)
            return fd;

        int error = errno;
        close(fd);

        if (attempt == 3 || (error != ENOENT && error != ECONNREFUSED)) {
            errno = error;
            fail("connect");
        }

        sleep(1);
    }
}

int main(int argc, char *argv[])
{
    if (argc != 2) {
        fprintf(stderr, "Usage: %s filename\n", argv[0]);
        return EXIT_FAILURE;
    }

    FILE *input = fopen(argv[1], "rb");
    if (input == NULL)
        fail("fopen");

    int fd = connect_to_server();
    char *buf = new_buffer();
    size_t n;

    while ((n = fread(buf, 1, 32, input)) > 0) {
        write_all(fd, buf, n);
        sleep(1);
    }

    if (ferror(input))
        fail("read file");

    free(buf);
    fclose(input);
    close(fd);
    return 0;
}
