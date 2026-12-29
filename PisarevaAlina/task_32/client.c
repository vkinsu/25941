#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <time.h>
#include <sys/types.h>
#include <sys/socket.h>
#include <sys/un.h>

#define SOCKET_PATH "/tmp/upper_socket_a_pisareva1_25941"
#define BUFFER_SIZE 64

static double now_sec(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec + ts.tv_nsec / 1e9;
}

int main(int argc, char *argv[]) {
    int sock_fd;
    struct sockaddr_un server_addr;
    char buffer[BUFFER_SIZE];
    FILE *fp;
    size_t nread;
    double t0, t1;

    if (argc < 2) {
        fprintf(stderr, "Использование: %s <файл_с_текстом>\n", argv[0]);
        exit(EXIT_FAILURE);
    }

    fp = fopen(argv[1], "r");
    if (fp == NULL) {
        perror("fopen");
        exit(EXIT_FAILURE);
    }

    if ((sock_fd = socket(AF_UNIX, SOCK_STREAM, 0)) == -1) {
        perror("socket");
        fclose(fp);
        exit(EXIT_FAILURE);
    }

    memset(&server_addr, 0, sizeof(server_addr));
    server_addr.sun_family = AF_UNIX;
    strncpy(server_addr.sun_path, SOCKET_PATH, sizeof(server_addr.sun_path) - 1);

    t0 = now_sec();

    if (connect(sock_fd, (struct sockaddr *)&server_addr, sizeof(server_addr)) == -1) {
        perror("connect");
        close(sock_fd);
        fclose(fp);
        exit(EXIT_FAILURE);
    }

    while ((nread = fread(buffer, 1, BUFFER_SIZE, fp)) > 0) {
        size_t written = 0;
        while (written < nread) {
            ssize_t w = write(sock_fd, buffer + written, nread - written);
            if (w == -1) {
                perror("write");
                close(sock_fd);
                fclose(fp);
                exit(EXIT_FAILURE);
            }
            written += w;
        }
        usleep(5000);
    }

    if (ferror(fp)) {
        perror("fread");
    }

    fclose(fp);
    close(sock_fd);

    t1 = now_sec();
    printf("[client %s] время: %.6f сек\n", argv[1], t1 - t0);
    return 0;
}
